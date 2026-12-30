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
import android.bluetooth.le.ScanCallback
import android.bluetooth.le.ScanResult
import android.bluetooth.le.ScanSettings
import android.content.Context
import android.os.Build
import android.os.ParcelUuid
import android.util.Log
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
import org.json.JSONArray
import org.json.JSONObject
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import java.util.TimeZone
import java.util.UUID

/**
 * Android 12+ (API 31+) BLE GATT central for OBDLink CX (0xFFF0 / 0xFFF1 / 0xFFF2).
 * Handles automatic bonding/reconnection, 247-byte MTU negotiation, continuous SAE Mode 01 +
 * JLR Mode 22 polling, Mode 03/04 DTC operations, and the built-in 19-PID P400 discovery prober.
 */
@SuppressLint("MissingPermission")
class ObdBleManager(
    private val context: Context,
    private val onTelemetryUpdated: () -> Unit,
    private val onDtcResult: (List<ObdProtocol.DtcEntry>) -> Unit,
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
    }

    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private val cmdMutex = Mutex()
    private val rxLock = Any()
    private val rxBuf = StringBuilder()

    @Volatile private var promptDeferred: CompletableDeferred<String>? = null
    @Volatile private var gattReadyDeferred: CompletableDeferred<Boolean>? = null

    private val btManager = context.getSystemService(Context.BLUETOOTH_SERVICE) as BluetoothManager
    private val btAdapter: BluetoothAdapter? get() = btManager.adapter
    private val prefs = context.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE)

    @Volatile private var gatt: BluetoothGatt? = null
    @Volatile private var writeChar: BluetoothGattCharacteristic? = null
    @Volatile private var notifyChar: BluetoothGattCharacteristic? = null
    @Volatile private var connectedDevice: BluetoothDevice? = null
    @Volatile private var isScanning = false
    @Volatile private var stopped = false

    @Volatile var isConnected: Boolean = false
        private set
    @Volatile var statusText: String = "SCANNING..."
        private set
    @Volatile var infoLine: String = "Waiting for OBDLink CX"
        private set

    val parserState = ObdProtocol.ParserState()
    private var pollJob: Job? = null
    private var scanTimeoutJob: Job? = null
    private var reconnectJob: Job? = null
    private var pollCountWindow = 0
    private var pollWindowStartMs = System.currentTimeMillis()
    @Volatile private var currentPollHz = 0.0f

    fun start() {
        stopped = false
        connectOrScan()
    }

    fun stop() {
        stopped = true
        stopScan()
        pollJob?.cancel()
        reconnectJob?.cancel()
        closeGatt()
        scope.cancel()
    }

    fun forgetAndRescan() {
        scope.launch {
            cmdMutex.withLock {
                pollJob?.cancel()
                reconnectJob?.cancel()
                val oldDev = connectedDevice
                prefs.edit().remove(KEY_LAST_MAC).apply()
                closeGatt()
                if (oldDev != null) {
                    try {
                        val m = oldDev.javaClass.getMethod("removeBond")
                        m.invoke(oldDev)
                    } catch (e: Exception) {
                        Log.w(TAG, "removeBond reflection failed: ${e.message}")
                    }
                }
                isConnected = false
                statusText = "SCANNING..."
                infoLine = "Bond cleared — scanning..."
                clearAllMetricValidity()
                onTelemetryUpdated()
                delay(400)
                startBleScan()
            }
        }
    }

    fun scanDtcs() {
        scope.launch {
            if (!isConnected) {
                onDtcResult(emptyList())
                return@launch
            }
            val dtcs = cmdMutex.withLock {
                ensureHeader("7E0")
                val resp = sendAtCommand("03", 2500L)
                ObdProtocol.parseDtcResponse(resp) ?: emptyList()
            }
            onDtcResult(dtcs)
        }
    }

    fun clearDtcs() {
        scope.launch {
            if (!isConnected) return@launch
            cmdMutex.withLock {
                ensureHeader("7E0")
                sendAtCommand("04", 2500L)
            }
            onDtcResult(emptyList())
        }
    }

    fun runPidProbe(saveReportToDownloads: (String, String) -> String?) {
        scope.launch {
            if (!isConnected) {
                onProbeProgress(JSONObject().apply {
                    put("statusText", "NOT CONNECTED")
                    put("done", true)
                    put("error", "OBDLink CX is not connected. Plug dongle into Defender with ignition ON and wait for green OBDLink badge.")
                    put("results", JSONArray())
                })
                return@launch
            }

            cmdMutex.withLock {
                val results = mutableListOf<ObdProtocol.ProbeResult>()
                val total = ObdProtocol.P400_PROBE_LIST.size

                onProbeProgress(JSONObject().apply {
                    put("statusText", "INITIALIZING STN2120...")
                    put("done", false)
                    put("results", JSONArray())
                })

                for (initCmd in ObdProtocol.PROBE_INIT_CMDS) {
                    sendAtCommand(initCmd, if (initCmd == "ATZ") 3000L else 1500L)
                }

                var activeHdr = ""
                ObdProtocol.P400_PROBE_LIST.forEachIndexed { idx, spec ->
                    if (spec.header != activeHdr) {
                        sendAtCommand("ATSH${spec.header}", 1200L)
                        activeHdr = spec.header
                    }
                    val resp = sendAtCommand(spec.command, 1600L)
                    val st = ObdProtocol.classifyProbeResponse(spec.command, resp)
                    results.add(
                        ObdProtocol.ProbeResult(
                            module = spec.module,
                            header = spec.header,
                            command = spec.command,
                            description = spec.description,
                            status = st,
                            rawResponse = resp
                        )
                    )
                    onProbeProgress(JSONObject().apply {
                        put("statusText", "PROBING ${idx + 1} / $total...")
                        put("done", false)
                        put("results", probeResultsToJsonArray(results))
                    })
                }

                // Restore compact polling settings (ATS0, ATH0, ATAT2) for normal gauges
                for (c in listOf("ATS0", "ATH0", "ATAT2")) {
                    sendAtCommand(c, 1200L)
                }
                parserState.activeHeader = ""

                val isoUtc = SimpleDateFormat("yyyy-MM-dd'T'HH:mm:ss'Z'", Locale.US).apply {
                    timeZone = TimeZone.getTimeZone("UTC")
                }.format(Date())
                val fileTs = SimpleDateFormat("yyyyMMdd_HHmmss", Locale.US).format(Date())
                val reportObj = JSONObject().apply {
                    put("timestamp_utc", isoUtc)
                    put("device", JSONObject().apply {
                        put("name", connectedDevice?.name ?: "OBDLink CX")
                        put("address", connectedDevice?.address ?: "")
                    })
                    put("results", probeResultsToJsonArray(results))
                }
                val prettyJson = reportObj.toString(2)
                val savedPath = saveReportToDownloads("DefenderL663_p400_probe_$fileTs.json", prettyJson)
                val hits = results.count { it.status == "HIT" }

                onProbeProgress(JSONObject().apply {
                    put("statusText", "DONE ($hits / $total HIT)")
                    put("done", true)
                    put("results", probeResultsToJsonArray(results))
                    put("reportJson", prettyJson)
                    put("savedPath", savedPath ?: "Copied in memory (tap COPY JSON REPORT)")
                })
            }
        }
    }

    private fun probeResultsToJsonArray(results: List<ObdProtocol.ProbeResult>): JSONArray {
        val arr = JSONArray()
        for (r in results) {
            arr.put(JSONObject().apply {
                put("module", r.module)
                put("header", r.header)
                put("command", r.command)
                put("description", r.description)
                put("status", r.status)
                put("raw_response", r.rawResponse)
            })
        }
        return arr
    }

    private fun connectOrScan() {
        val adapter = btAdapter
        if (adapter == null || !adapter.isEnabled) {
            isConnected = false
            statusText = "BT OFF"
            infoLine = "Enable Bluetooth on Pixel"
            onTelemetryUpdated()
            scheduleReconnect(3000L)
            return
        }

        // Fast-path: check saved MAC or already-bonded OBDLink CX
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

        isScanning = true
        statusText = "SCANNING..."
        infoLine = "Scanning for OBDLink CX..."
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
                infoLine = "OBDLink CX not found — retrying..."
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
            val dev = result.device ?: return
            val name = dev.name ?: result.scanRecord?.deviceName ?: ""
            val hasSvc = result.scanRecord?.serviceUuids?.any { it == ParcelUuid(SVC_UUID) } == true
            if (hasSvc || name.contains("OBDLink", ignoreCase = true)) {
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

    private fun connectDevice(device: BluetoothDevice) {
        closeGatt()
        connectedDevice = device
        statusText = "CONNECTING..."
        infoLine = "Connecting ${device.name ?: device.address}"
        onTelemetryUpdated()
        gattReadyDeferred = CompletableDeferred()
        gatt = device.connectGatt(context, false, gattCallback, BluetoothDevice.TRANSPORT_LE)
    }

    private fun closeGatt() {
        try {
            gatt?.disconnect()
            gatt?.close()
        } catch (_: Exception) {
        }
        gatt = null
        writeChar = null
        notifyChar = null
        isConnected = false
    }

    private fun scheduleReconnect(delayMs: Long) {
        if (stopped) return
        reconnectJob?.cancel()
        reconnectJob = scope.launch {
            delay(delayMs)
            if (!stopped && !isConnected) {
                startBleScan()
            }
        }
    }

    private fun clearAllMetricValidity() {
        for (slot in ObdProtocol.PollSlot.entries) {
            parserState.valid[slot.metricKey] = false
        }
        parserState.activeHeader = ""
    }

    private val gattCallback = object : BluetoothGattCallback() {
        override fun onConnectionStateChange(g: BluetoothGatt, status: Int, newState: Int) {
            if (newState == BluetoothProfile.STATE_CONNECTED && status == BluetoothGatt.GATT_SUCCESS) {
                Log.i(TAG, "GATT connected; requesting 247-byte MTU")
                prefs.edit().putString(KEY_LAST_MAC, g.device.address).apply()
                if (!g.requestMtu(247)) {
                    g.discoverServices()
                }
            } else {
                Log.w(TAG, "GATT disconnected (status=$status, state=$newState)")
                pollJob?.cancel()
                gattReadyDeferred?.complete(false)
                promptDeferred?.complete("STOPPED")
                closeGatt()
                clearAllMetricValidity()
                statusText = "NO OBD"
                infoLine = "Disconnected — reconnecting..."
                onTelemetryUpdated()
                scheduleReconnect(2500L)
            }
        }

        override fun onMtuChanged(g: BluetoothGatt, mtu: Int, status: Int) {
            Log.i(TAG, "MTU negotiated: $mtu (status=$status)")
            g.discoverServices()
        }

        override fun onServicesDiscovered(g: BluetoothGatt, status: Int) {
            if (status != BluetoothGatt.GATT_SUCCESS) {
                Log.e(TAG, "Service discovery failed: $status")
                closeGatt()
                scheduleReconnect(2500L)
                return
            }
            val svc = g.getService(SVC_UUID)
            val nChar = svc?.getCharacteristic(NOTIFY_UUID)
            val wChar = svc?.getCharacteristic(WRITE_UUID)
            if (svc == null || nChar == null || wChar == null) {
                Log.e(TAG, "OBDLink FFF0/FFF1/FFF2 characteristics missing")
                closeGatt()
                scheduleReconnect(3000L)
                return
            }
            notifyChar = nChar
            writeChar = wChar
            g.setCharacteristicNotification(nChar, true)
            val cccd = nChar.getDescriptor(CCCD_UUID)
            if (cccd != null) {
                writeDescriptorCompat(g, cccd, BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE)
            } else {
                onGattSubscribed(g)
            }
        }

        override fun onDescriptorWrite(g: BluetoothGatt, descriptor: BluetoothGattDescriptor, status: Int) {
            if (status == BluetoothGatt.GATT_SUCCESS) {
                onGattSubscribed(g)
            } else {
                Log.e(TAG, "CCCD write failed: $status")
                closeGatt()
                scheduleReconnect(2500L)
            }
        }

        @Deprecated("Deprecated in API 33")
        override fun onCharacteristicChanged(g: BluetoothGatt, characteristic: BluetoothGattCharacteristic) {
            @Suppress("DEPRECATION")
            val bytes = characteristic.value ?: return
            handleNotifyBytes(bytes)
        }

        override fun onCharacteristicChanged(
            g: BluetoothGatt,
            characteristic: BluetoothGattCharacteristic,
            value: ByteArray
        ) {
            handleNotifyBytes(value)
        }
    }

    private fun onGattSubscribed(g: BluetoothGatt) {
        isConnected = true
        statusText = "OBDLink"
        infoLine = "${g.device.name ?: "OBDLink CX"} connected"
        gattReadyDeferred?.complete(true)
        onTelemetryUpdated()
        startPollingLoop()
    }

    private fun handleNotifyBytes(bytes: ByteArray) {
        val text = String(bytes, Charsets.US_ASCII)
        var completed: String? = null
        synchronized(rxLock) {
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

    private fun writeDescriptorCompat(g: BluetoothGatt, desc: BluetoothGattDescriptor, value: ByteArray) {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            g.writeDescriptor(desc, value)
        } else {
            @Suppress("DEPRECATION")
            desc.value = value
            @Suppress("DEPRECATION")
            g.writeDescriptor(desc)
        }
    }

    private fun writeCharCompat(g: BluetoothGatt, char: BluetoothGattCharacteristic, data: ByteArray) {
        val writeType = if ((char.properties and BluetoothGattCharacteristic.PROPERTY_WRITE_NO_RESPONSE) != 0) {
            BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE
        } else {
            BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT
        }
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            g.writeCharacteristic(char, data, writeType)
        } else {
            @Suppress("DEPRECATION")
            char.writeType = writeType
            @Suppress("DEPRECATION")
            char.value = data
            @Suppress("DEPRECATION")
            g.writeCharacteristic(char)
        }
    }

    private suspend fun sendAtCommand(cmd: String, timeoutMs: Long = 1500L): String {
        val g = gatt ?: return "STOPPED"
        val w = writeChar ?: return "STOPPED"
        synchronized(rxLock) { rxBuf.setLength(0) }
        val def = CompletableDeferred<String>()
        promptDeferred = def
        writeCharCompat(g, w, "$cmd\r".toByteArray(Charsets.US_ASCII))
        val raw = withTimeoutOrNull(timeoutMs) { def.await() } ?: "TIMEOUT"
        promptDeferred = null
        return raw.replace('\r', ' ').trim(' ', '>', '\n')
    }

    private suspend fun ensureHeader(hdr: String) {
        if (parserState.activeHeader != hdr) {
            sendAtCommand("ATSH$hdr", 1000L)
            parserState.activeHeader = hdr
        }
    }

    private fun startPollingLoop() {
        pollJob?.cancel()
        pollJob = scope.launch {
            cmdMutex.withLock {
                for (c in ObdProtocol.INIT_CMDS) {
                    if (!isActive || !isConnected) return@launch
                    sendAtCommand(c, if (c == "ATZ") 3000L else 1200L)
                }
                parserState.activeHeader = ""
            }

            var cycle = 0
            pollCountWindow = 0
            pollWindowStartMs = System.currentTimeMillis()

            while (isActive && isConnected) {
                for (slot in ObdProtocol.PollSlot.entries) {
                    if (!isActive || !isConnected) break
                    // Poll Barometric pressure every 20 cycles (slow-changing ambient pressure)
                    if (slot == ObdProtocol.PollSlot.BARO && parserState.baroValid && (cycle % 20 != 0)) {
                        continue
                    }
                    cmdMutex.withLock {
                        if (!isConnected) return@withLock
                        ensureHeader(slot.canHeader)
                        val resp = sendAtCommand(slot.command, 1000L)
                        ObdProtocol.parsePollResponse(parserState, slot, resp)
                    }
                    pollCountWindow++
                }
                cycle++
                val now = System.currentTimeMillis()
                val elapsed = now - pollWindowStartMs
                if (elapsed >= 2000L) {
                    currentPollHz = (pollCountWindow * 1000.0f) / elapsed.toFloat()
                    pollCountWindow = 0
                    pollWindowStartMs = now
                    infoLine = String.format(Locale.US, "OBDLink CX • %.1f PID/s", currentPollHz)
                }
                onTelemetryUpdated()
                delay(40L)
            }
        }
    }
}
