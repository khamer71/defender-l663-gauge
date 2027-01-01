package com.defenderl663.gauge

import android.annotation.SuppressLint
import android.bluetooth.BluetoothAdapter
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothGatt
import android.bluetooth.BluetoothGattCallback
import android.bluetooth.BluetoothGattCharacteristic
import android.bluetooth.BluetoothGattDescriptor
import android.bluetooth.BluetoothManager
import android.bluetooth.BluetoothProfile
import android.bluetooth.BluetoothStatusCodes
import android.bluetooth.le.ScanCallback
import android.bluetooth.le.ScanResult
import android.bluetooth.le.ScanSettings
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.os.Build
import android.os.ParcelUuid
import android.util.Log
import androidx.core.content.ContextCompat
import kotlinx.coroutines.CompletableDeferred
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withTimeoutOrNull
import org.json.JSONObject
import java.util.UUID
import java.util.concurrent.atomic.AtomicBoolean

/**
 * Internal command-transport seam shared between [ObdBleManager] (BLE GATT transport),
 * [ObdLivePoller] (continuous polling & DTCs), and [ObdDiagnosticProber] (PID/TCCM discovery).
 */
internal interface ObdCommandTransport {
    val parserState: ObdProtocol.ParserState
    val isConnected: Boolean
    val statusText: String
    val connectedDeviceName: String?
    val connectedDeviceAddress: String?

    fun isActiveGatt(targetGatt: BluetoothGatt): Boolean
    fun hasActiveGatt(): Boolean
    fun launchIo(block: suspend CoroutineScope.() -> Unit): Job
    suspend fun <T> withCommandLock(block: suspend () -> T): T
    suspend fun sendCommand(cmd: String, timeoutMs: Long = 1500L): String
    fun updateState(connected: Boolean? = null, status: String? = null, info: String? = null)
    fun clearAllMetricValidity()
    fun notifyTelemetry()
    suspend fun onInitFailed()
}

/**
 * Android 12+ (API 31+) BLE GATT central for OBDLink CX (0xFFF0 / 0xFFF1 / 0xFFF2).
 * Owns BLE scanning, bonding (ACTION_BOND_STATE_CHANGED), 247-byte MTU negotiation,
 * stale-GATT callback guards, connect watchdogs, and serialized ASCII command transport.
 * Delegates live telemetry/DTC polling to [ObdLivePoller] and interactive P400/TCCM
 * discovery probes to [ObdDiagnosticProber].
 */
@SuppressLint("MissingPermission")
class ObdBleManager(
    private val context: Context,
    private val onTelemetryUpdated: () -> Unit,
    private val onDtcResult: (List<ObdProtocol.DtcEntry>?, String?) -> Unit,
    private val onProbeProgress: (JSONObject) -> Unit
) {
    companion object {
        private const val TAG = "ObdBleManager"
        private val SVC_UUID = UUID.fromString("0000fff0-0000-1000-8000-00805f9b34fb")
        private val NOTIFY_UUID = UUID.fromString("0000fff1-0000-1000-8000-00805f9b34fb")
        private val WRITE_UUID = UUID.fromString("0000fff2-0000-1000-8000-00805f9b34fb")
        private val CCCD_UUID = UUID.fromString("00002902-0000-1000-8000-00805f9b34fb")
        private const val PREFS_NAME = "defender_ble_prefs"
        private const val KEY_LAST_MAC = "last_obd_mac"
        private const val MAX_RX_BUF_CHARS = 4096
        private const val CONNECT_TIMEOUT_MS = 15_000L
        private const val BOND_TIMEOUT_MS = 35_000L
        private const val GATT_AUTH_FAIL_137 = 137
    }

    private var scope: CoroutineScope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private val cmdMutex = Mutex()
    private val rxLock = Any()
    private val rxBuf = StringBuilder()
    private val scanTransitionLock = AtomicBoolean(false)
    private val started = AtomicBoolean(false)

    @Volatile private var promptDeferred: CompletableDeferred<String>? = null
    @Volatile private var pendingBondForCccd = false
    @Volatile private var bondReceiverRegistered = false

    private val btManager = context.getSystemService(Context.BLUETOOTH_SERVICE) as BluetoothManager
    private val btAdapter: BluetoothAdapter? get() = btManager.adapter
    private val prefs = context.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE)

    @Volatile private var gatt: BluetoothGatt? = null
    @Volatile private var writeChar: BluetoothGattCharacteristic? = null
    @Volatile private var notifyChar: BluetoothGattCharacteristic? = null
    @Volatile private var connectedDevice: BluetoothDevice? = null
    @Volatile private var isScanning = false
    @Volatile private var stopped = true

    @Volatile var isConnected: Boolean = false
        private set
    @Volatile var statusText: String = "SCANNING..."
        private set
    @Volatile var infoLine: String = "Waiting for OBD-II adapter"
        private set

    val parserState = ObdProtocol.ParserState()
    private var scanTimeoutJob: Job? = null
    private var reconnectJob: Job? = null
    private var connectWatchdogJob: Job? = null

    private inner class TransportBridge : ObdCommandTransport {
        override val parserState: ObdProtocol.ParserState get() = this@ObdBleManager.parserState
        override val isConnected: Boolean get() = this@ObdBleManager.isConnected
        override val statusText: String get() = this@ObdBleManager.statusText
        override val connectedDeviceName: String? get() = connectedDevice?.name
        override val connectedDeviceAddress: String? get() = connectedDevice?.address

        override fun isActiveGatt(targetGatt: BluetoothGatt): Boolean = gatt === targetGatt
        override fun hasActiveGatt(): Boolean = gatt != null
        override fun launchIo(block: suspend CoroutineScope.() -> Unit): Job = scope.launch(block = block)

        override suspend fun <T> withCommandLock(block: suspend () -> T): T = cmdMutex.withLock { block() }

        override suspend fun sendCommand(cmd: String, timeoutMs: Long): String = sendAtCommand(cmd, timeoutMs)

        override fun updateState(connected: Boolean?, status: String?, info: String?) {
            if (connected != null) this@ObdBleManager.isConnected = connected
            if (status != null) this@ObdBleManager.statusText = status
            if (info != null) this@ObdBleManager.infoLine = info
        }

        override fun clearAllMetricValidity() = this@ObdBleManager.clearAllMetricValidity()

        override fun notifyTelemetry() = onTelemetryUpdated()

        override suspend fun onInitFailed() {
            closeGattClean(sendDisconnect = true)
            this@ObdBleManager.statusText = "NO OBD"
            this@ObdBleManager.infoLine = "OBD-II init failed — retrying..."
            onTelemetryUpdated()
            scheduleReconnect(2500L)
        }
    }

    private val transport: ObdCommandTransport = TransportBridge()
    private val livePoller = ObdLivePoller(transport, onDtcResult)
    private val diagnosticProber = ObdDiagnosticProber(transport, onProbeProgress)

    private val bondReceiver = object : BroadcastReceiver() {
        override fun onReceive(ctx: Context, intent: Intent) {
            if (intent.action != BluetoothDevice.ACTION_BOND_STATE_CHANGED) return
            val dev = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                intent.getParcelableExtra(BluetoothDevice.EXTRA_DEVICE, BluetoothDevice::class.java)
            } else {
                @Suppress("DEPRECATION")
                intent.getParcelableExtra(BluetoothDevice.EXTRA_DEVICE)
            } ?: return
            val target = connectedDevice ?: return
            if (!dev.address.equals(target.address, ignoreCase = true)) return

            val state = intent.getIntExtra(BluetoothDevice.EXTRA_BOND_STATE, BluetoothDevice.ERROR)
            val prev = intent.getIntExtra(BluetoothDevice.EXTRA_PREVIOUS_BOND_STATE, BluetoothDevice.ERROR)
            Log.i(TAG, "Bond state changed for ${dev.address}: $prev -> $state")

            val activeGatt = gatt
            when (state) {
                BluetoothDevice.BOND_BONDING -> {
                    statusText = "PAIRING..."
                    infoLine = "Approve OBD-II pairing prompt"
                    armConnectWatchdog(BOND_TIMEOUT_MS)
                    onTelemetryUpdated()
                }
                BluetoothDevice.BOND_BONDED -> {
                    if (activeGatt != null && pendingBondForCccd) {
                        pendingBondForCccd = false
                        statusText = "CONNECTING..."
                        infoLine = "Bonded — subscribing..."
                        armConnectWatchdog(CONNECT_TIMEOUT_MS)
                        onTelemetryUpdated()
                        scope.launch {
                            delay(250L)
                            val g = gatt
                            if (g != null && g === activeGatt) {
                                subscribeNotificationsOrFail(g)
                            }
                        }
                    }
                }
                BluetoothDevice.BOND_NONE -> {
                    if (prev == BluetoothDevice.BOND_BONDING) {
                        pendingBondForCccd = false
                        statusText = "PAIR FAILED"
                        infoLine = "OBD-II pairing cancelled — retrying"
                        onTelemetryUpdated()
                        scope.launch {
                            closeGattClean(sendDisconnect = true)
                            scheduleReconnect(3000L)
                        }
                    }
                }
            }
        }
    }

    fun setPermissionDenied() {
        isConnected = false
        statusText = "BT PERM REQ"
        infoLine = "Grant Nearby Devices permission"
        onTelemetryUpdated()
    }

    fun start() {
        if (!started.compareAndSet(false, true)) return
        stopped = false
        if (!scope.isActive) {
            scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
        }
        registerBondReceiver()
        connectOrScan()
    }

    fun stop() {
        stopped = true
        started.set(false)
        unregisterBondReceiver()
        stopScan()
        connectWatchdogJob?.cancel()
        livePoller.stop()
        reconnectJob?.cancel()
        promptDeferred?.complete("STOPPED")
        closeGattImmediate(sendDisconnect = true)
        scope.cancel()
    }

    fun forgetAndRescan() {
        if (stopped) return
        // Interrupt active polling/commands immediately before locking cmdMutex
        livePoller.stop()
        reconnectJob?.cancel()
        connectWatchdogJob?.cancel()
        stopScan()
        promptDeferred?.complete("STOPPED")

        scope.launch {
            cmdMutex.withLock {
                val savedMac = prefs.getString(KEY_LAST_MAC, null)
                prefs.edit().remove(KEY_LAST_MAC).apply()
                pendingBondForCccd = false
                isConnected = false
                closeGattClean(sendDisconnect = true)

                val adapter = btAdapter
                val toUnbond = mutableListOf<BluetoothDevice>()
                connectedDevice?.let { toUnbond.add(it) }
                adapter?.bondedDevices?.forEach { dev ->
                    val name = dev.name ?: ""
                    if ((savedMac != null && dev.address.equals(savedMac, ignoreCase = true)) ||
                        name.contains("OBDLink", ignoreCase = true)
                    ) {
                        if (toUnbond.none { it.address.equals(dev.address, ignoreCase = true) }) {
                            toUnbond.add(dev)
                        }
                    }
                }
                for (dev in toUnbond) {
                    try {
                        val m = dev.javaClass.getMethod("removeBond")
                        m.invoke(dev)
                        Log.i(TAG, "Removed bond for ${dev.address}")
                    } catch (e: Exception) {
                        Log.w(TAG, "removeBond failed for ${dev.address}: ${e.message}")
                    }
                }
                connectedDevice = null
                statusText = "SCANNING..."
                infoLine = "Bond cleared — scanning..."
                clearAllMetricValidity()
                onTelemetryUpdated()
                delay(500L)
                if (!stopped) startBleScan()
            }
        }
    }

    fun scanDtcs() = livePoller.scanDtcs()

    fun clearDtcs() = livePoller.clearDtcs()

    fun cancelProbe() = diagnosticProber.cancelProbe()

    fun runPidProbe(saveReportToDownloads: (String, String) -> String?) =
        diagnosticProber.runPidProbe(saveReportToDownloads)

    fun runTccmDiscovery(
        recheckHitsOnly: Boolean,
        saveReportToDownloads: (String, String) -> String?
    ) = diagnosticProber.runTccmDiscovery(recheckHitsOnly, saveReportToDownloads)

    fun runFastSignalSnapshot(onResult: (JSONObject) -> Unit) =
        diagnosticProber.runFastSignalSnapshot(onResult)

    private fun registerBondReceiver() {
        if (bondReceiverRegistered) return
        try {
            val filter = IntentFilter(BluetoothDevice.ACTION_BOND_STATE_CHANGED)
            ContextCompat.registerReceiver(context, bondReceiver, filter, ContextCompat.RECEIVER_EXPORTED)
            bondReceiverRegistered = true
        } catch (e: Exception) {
            Log.w(TAG, "Failed to register bondReceiver: ${e.message}")
        }
    }

    private fun unregisterBondReceiver() {
        if (!bondReceiverRegistered) return
        try {
            context.unregisterReceiver(bondReceiver)
        } catch (_: Exception) {
        }
        bondReceiverRegistered = false
    }

    private fun connectOrScan() {
        val adapter = btAdapter
        if (adapter == null || !adapter.isEnabled) {
            isConnected = false
            statusText = "BT OFF"
            infoLine = "Enable Bluetooth"
            onTelemetryUpdated()
            scheduleReconnect(3000L)
            return
        }

        val savedMac = prefs.getString(KEY_LAST_MAC, null)
        val bonded = adapter.bondedDevices.orEmpty()
        val match = bonded.firstOrNull { savedMac != null && it.address.equals(savedMac, ignoreCase = true) }
            ?: bonded.firstOrNull { (it.name ?: "").contains("OBDLink", ignoreCase = true) }

        if (match != null) {
            Log.i(TAG, "Fast-connecting to bonded OBDLink: ${match.name} (${match.address})")
            connectDevice(match)
        } else {
            startBleScan()
        }
    }

    private fun startBleScan() {
        if (stopped || isScanning) return
        val scanner = btAdapter?.bluetoothLeScanner
        if (scanner == null) {
            statusText = "BT OFF"
            infoLine = "Bluetooth scanner unavailable"
            onTelemetryUpdated()
            scheduleReconnect(3000L)
            return
        }

        scanTransitionLock.set(false)
        isScanning = true
        statusText = "SCANNING..."
        infoLine = "Scanning for OBD-II adapter..."
        onTelemetryUpdated()

        val settings = ScanSettings.Builder()
            .setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY)
            .build()
        try {
            scanner.startScan(null, settings, scanCallback)
        } catch (e: Exception) {
            Log.e(TAG, "startScan failed: ${e.message}")
            isScanning = false
            scheduleReconnect(3000L)
            return
        }

        scanTimeoutJob?.cancel()
        scanTimeoutJob = scope.launch {
            delay(10_000L)
            if (isScanning && !isConnected) {
                stopScan()
                statusText = "NO OBD"
                infoLine = "OBD-II adapter not found — retrying..."
                onTelemetryUpdated()
                scheduleReconnect(3000L)
            }
        }
    }

    private fun stopScan() {
        if (!isScanning) return
        isScanning = false
        scanTimeoutJob?.cancel()
        try {
            btAdapter?.bluetoothLeScanner?.stopScan(scanCallback)
        } catch (_: Exception) {
        }
    }

    private val scanCallback = object : ScanCallback() {
        override fun onScanResult(callbackType: Int, result: ScanResult) {
            if (!isScanning || gatt != null) return
            val dev = result.device ?: return
            val name = dev.name?.takeIf { it.isNotBlank() } ?: result.scanRecord?.deviceName.orEmpty()
            val hasSvc = result.scanRecord?.serviceUuids?.any { it == ParcelUuid(SVC_UUID) } == true
            if (hasSvc || name.contains("OBDLink", ignoreCase = true)) {
                if (!scanTransitionLock.compareAndSet(false, true)) return
                Log.i(TAG, "Found OBDLink CX: $name (${dev.address})")
                stopScan()
                connectDevice(dev)
            }
        }

        override fun onScanFailed(errorCode: Int) {
            Log.w(TAG, "BLE scan failed: $errorCode")
            isScanning = false
            statusText = "NO OBD"
            infoLine = "BLE scan err $errorCode"
            onTelemetryUpdated()
            scheduleReconnect(3000L)
        }
    }

    private fun armConnectWatchdog(timeoutMs: Long) {
        connectWatchdogJob?.cancel()
        connectWatchdogJob = scope.launch {
            delay(timeoutMs)
            if (!stopped && !isConnected) {
                Log.w(TAG, "Connect/setup watchdog fired after ${timeoutMs}ms — falling back to scan")
                pendingBondForCccd = false
                closeGattClean(sendDisconnect = true)
                statusText = "NO OBD"
                infoLine = "Connection timed out — scanning..."
                onTelemetryUpdated()
                startBleScan()
            }
        }
    }

    private fun connectDevice(device: BluetoothDevice) {
        closeGattImmediate(sendDisconnect = false)
        connectedDevice = device
        pendingBondForCccd = false
        statusText = "CONNECTING..."
        infoLine = "Connecting ${device.name?.takeIf { it.isNotBlank() } ?: device.address}"
        onTelemetryUpdated()
        armConnectWatchdog(CONNECT_TIMEOUT_MS)
        gatt = device.connectGatt(context, false, gattCallback, BluetoothDevice.TRANSPORT_LE)
    }

    private suspend fun closeGattClean(sendDisconnect: Boolean) {
        val g = gatt
        gatt = null
        writeChar = null
        notifyChar = null
        isConnected = false
        if (g != null) {
            try {
                if (sendDisconnect) {
                    g.disconnect()
                    delay(150L)
                }
                g.close()
            } catch (_: Exception) {
            }
        }
    }

    private fun closeGattImmediate(sendDisconnect: Boolean) {
        val g = gatt
        gatt = null
        writeChar = null
        notifyChar = null
        isConnected = false
        if (g != null) {
            try {
                if (sendDisconnect) g.disconnect()
                g.close()
            } catch (_: Exception) {
            }
        }
    }

    private fun scheduleReconnect(delayMs: Long) {
        if (stopped) return
        reconnectJob?.cancel()
        reconnectJob = scope.launch {
            delay(delayMs)
            if (!stopped && !isConnected && gatt == null) {
                startBleScan()
            }
        }
    }

    private fun clearAllMetricValidity() {
        for (slot in ObdProtocol.PollSlot.entries) {
            parserState.valid[slot.metricKey] = false
        }
        parserState.clearExtendedValidity()
        parserState.activeHeader = ""
    }

    private fun subscribeNotificationsOrFail(g: BluetoothGatt) {
        val nChar = notifyChar ?: return
        g.setCharacteristicNotification(nChar, true)
        val cccd = nChar.getDescriptor(CCCD_UUID)
        if (cccd == null) {
            onGattSubscribed(g)
            return
        }
        val ok = writeDescriptorCompat(g, cccd, BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE)
        if (!ok) {
            Log.e(TAG, "writeDescriptorCompat returned failure")
            scope.launch {
                closeGattClean(sendDisconnect = true)
                scheduleReconnect(2500L)
            }
        }
    }

    private val gattCallback = object : BluetoothGattCallback() {
        override fun onConnectionStateChange(g: BluetoothGatt, status: Int, newState: Int) {
            if (g !== gatt) {
                if (newState == BluetoothProfile.STATE_DISCONNECTED) {
                    try { g.close() } catch (_: Exception) {}
                }
                return
            }

            if (newState == BluetoothProfile.STATE_CONNECTED && status == BluetoothGatt.GATT_SUCCESS) {
                Log.i(TAG, "GATT connected; requesting 247-byte MTU")
                if (!g.requestMtu(247)) {
                    if (!g.discoverServices()) {
                        scope.launch {
                            closeGattClean(sendDisconnect = true)
                            scheduleReconnect(2500L)
                        }
                    }
                }
            } else {
                Log.w(TAG, "GATT disconnected (status=$status, state=$newState)")
                connectWatchdogJob?.cancel()
                livePoller.stop()
                promptDeferred?.complete("STOPPED")
                pendingBondForCccd = false
                closeGattImmediate(sendDisconnect = false)
                clearAllMetricValidity()
                statusText = "NO OBD"
                infoLine = "Disconnected (err $status) — reconnecting..."
                onTelemetryUpdated()
                scheduleReconnect(2500L)
            }
        }

        override fun onMtuChanged(g: BluetoothGatt, mtu: Int, status: Int) {
            if (g !== gatt) return
            Log.i(TAG, "MTU negotiated: $mtu (status=$status)")
            if (!g.discoverServices()) {
                scope.launch {
                    closeGattClean(sendDisconnect = true)
                    scheduleReconnect(2500L)
                }
            }
        }

        override fun onServicesDiscovered(g: BluetoothGatt, status: Int) {
            if (g !== gatt) return
            if (status != BluetoothGatt.GATT_SUCCESS) {
                Log.e(TAG, "Service discovery failed: $status")
                scope.launch {
                    closeGattClean(sendDisconnect = true)
                    scheduleReconnect(2500L)
                }
                return
            }
            val svc = g.getService(SVC_UUID)
            val nChar = svc?.getCharacteristic(NOTIFY_UUID)
            val wChar = svc?.getCharacteristic(WRITE_UUID)
            if (svc == null || nChar == null || wChar == null) {
                Log.e(TAG, "OBDLink FFF0/FFF1/FFF2 characteristics missing")
                scope.launch {
                    closeGattClean(sendDisconnect = true)
                    scheduleReconnect(3000L)
                }
                return
            }
            notifyChar = nChar
            writeChar = wChar

            // OBDLink CX requires BLE bonding: proactively initiate bonding if unbonded
            val bondState = g.device.bondState
            if (bondState == BluetoothDevice.BOND_NONE) {
                Log.i(TAG, "Device unbonded — calling createBond() before CCCD subscribe")
                pendingBondForCccd = true
                statusText = "PAIRING..."
                infoLine = "Approve OBD-II pairing prompt"
                armConnectWatchdog(BOND_TIMEOUT_MS)
                onTelemetryUpdated()
                if (!g.device.createBond()) {
                    Log.w(TAG, "createBond() returned false; trying CCCD subscribe directly")
                    pendingBondForCccd = false
                    subscribeNotificationsOrFail(g)
                }
                return
            } else if (bondState == BluetoothDevice.BOND_BONDING) {
                pendingBondForCccd = true
                statusText = "PAIRING..."
                infoLine = "Waiting for OBD-II pairing..."
                armConnectWatchdog(BOND_TIMEOUT_MS)
                onTelemetryUpdated()
                return
            }

            subscribeNotificationsOrFail(g)
        }

        override fun onDescriptorWrite(g: BluetoothGatt, descriptor: BluetoothGattDescriptor, status: Int) {
            if (g !== gatt) return
            if (status == BluetoothGatt.GATT_SUCCESS) {
                onGattSubscribed(g)
            } else if (status == BluetoothGatt.GATT_INSUFFICIENT_AUTHENTICATION ||
                status == BluetoothGatt.GATT_INSUFFICIENT_ENCRYPTION ||
                status == GATT_AUTH_FAIL_137
            ) {
                Log.i(TAG, "CCCD requires encryption/auth (status=$status) — awaiting bond completion")
                pendingBondForCccd = true
                statusText = "PAIRING..."
                infoLine = "Approve OBD-II pairing prompt"
                armConnectWatchdog(BOND_TIMEOUT_MS)
                onTelemetryUpdated()
                if (g.device.bondState == BluetoothDevice.BOND_NONE) {
                    g.device.createBond()
                }
            } else {
                Log.e(TAG, "CCCD write failed: $status")
                scope.launch {
                    closeGattClean(sendDisconnect = true)
                    scheduleReconnect(2500L)
                }
            }
        }

        @Deprecated("Deprecated in API 33")
        override fun onCharacteristicChanged(g: BluetoothGatt, characteristic: BluetoothGattCharacteristic) {
            if (g !== gatt) return
            @Suppress("DEPRECATION")
            val bytes = characteristic.value ?: return
            handleNotifyBytes(bytes)
        }

        override fun onCharacteristicChanged(
            g: BluetoothGatt,
            characteristic: BluetoothGattCharacteristic,
            value: ByteArray
        ) {
            if (g !== gatt) return
            handleNotifyBytes(value)
        }
    }

    private fun onGattSubscribed(g: BluetoothGatt) {
        connectWatchdogJob?.cancel()
        prefs.edit().putString(KEY_LAST_MAC, g.device.address).apply()
        statusText = "INIT..."
        infoLine = "Initializing OBD-II adapter..."
        onTelemetryUpdated()
        livePoller.start(g)
    }

    private fun handleNotifyBytes(bytes: ByteArray) {
        val text = String(bytes, Charsets.US_ASCII)
        var completed: String? = null
        synchronized(rxLock) {
            if (rxBuf.length + text.length > MAX_RX_BUF_CHARS) {
                rxBuf.setLength(0)
            }
            rxBuf.append(text)
            if (rxBuf.indexOf(">") >= 0) {
                completed = rxBuf.toString()
                rxBuf.setLength(0)
            }
        }
        if (completed != null) {
            promptDeferred?.complete(completed!!)
        }
    }

    private fun writeDescriptorCompat(g: BluetoothGatt, desc: BluetoothGattDescriptor, value: ByteArray): Boolean {
        return try {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                g.writeDescriptor(desc, value) == BluetoothStatusCodes.SUCCESS
            } else {
                @Suppress("DEPRECATION")
                desc.value = value
                @Suppress("DEPRECATION")
                g.writeDescriptor(desc)
            }
        } catch (e: Exception) {
            Log.e(TAG, "writeDescriptorCompat exception: ${e.message}")
            false
        }
    }

    private fun writeCharCompat(g: BluetoothGatt, char: BluetoothGattCharacteristic, data: ByteArray): Boolean {
        val writeType = if ((char.properties and BluetoothGattCharacteristic.PROPERTY_WRITE_NO_RESPONSE) != 0) {
            BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE
        } else {
            BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT
        }
        return try {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                g.writeCharacteristic(char, data, writeType) == BluetoothStatusCodes.SUCCESS
            } else {
                @Suppress("DEPRECATION")
                char.writeType = writeType
                @Suppress("DEPRECATION")
                char.value = data
                @Suppress("DEPRECATION")
                g.writeCharacteristic(char)
            }
        } catch (e: Exception) {
            Log.e(TAG, "writeCharCompat exception: ${e.message}")
            false
        }
    }

    private suspend fun sendAtCommand(cmd: String, timeoutMs: Long = 1500L): String {
        val g = gatt ?: return "STOPPED"
        val w = writeChar ?: return "STOPPED"
        synchronized(rxLock) { rxBuf.setLength(0) }
        val def = CompletableDeferred<String>()
        promptDeferred = def
        val data = "$cmd\r".toByteArray(Charsets.US_ASCII)
        var sent = writeCharCompat(g, w, data)
        if (!sent) {
            delay(40L)
            sent = writeCharCompat(g, w, data)
        }
        if (!sent) {
            promptDeferred = null
            return "STOPPED"
        }
        val raw = withTimeoutOrNull(timeoutMs) { def.await() }
        promptDeferred = null
        if (raw == null) {
            // Drain any late arriving response before returning so next command stays synchronized
            delay(120L)
            synchronized(rxLock) { rxBuf.setLength(0) }
            return "TIMEOUT"
        }
        // Preserve line boundaries (\r -> \n) for SEARCHING..., ISO-TP 0:/1:, and multi-ECU DTCs
        return raw.replace("\r\n", "\n").replace('\r', '\n').trim(' ', '>', '\n')
    }
}
