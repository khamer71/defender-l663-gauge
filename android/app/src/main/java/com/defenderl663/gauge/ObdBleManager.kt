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
import org.json.JSONArray
import org.json.JSONObject
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import java.util.TimeZone
import java.util.UUID
import java.util.concurrent.atomic.AtomicBoolean

/**
 * Android 12+ (API 31+) BLE GATT central for OBDLink CX (0xFFF0 / 0xFFF1 / 0xFFF2).
 * Handles BLE bonding (ACTION_BOND_STATE_CHANGED), 247-byte MTU negotiation, stale-GATT
 * callback guards, connect watchdogs, verified STN2120 init, ignition-OFF eviction,
 * functional-broadcast Mode 03/04 DTCs, and the built-in 19-PID P400 discovery prober.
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
        private const val IGN_OFF_FAIL_THRESHOLD = 18
        private const val GATT_AUTH_FAIL_137 = 137
    }

    private var scope: CoroutineScope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private val cmdMutex = Mutex()
    private val rxLock = Any()
    private val rxBuf = StringBuilder()
    private val scanTransitionLock = AtomicBoolean(false)
    private val isProbing = AtomicBoolean(false)
    private val started = AtomicBoolean(false)
    @Volatile private var probeCancelRequested = false
    @Volatile private var lastTccmHits: List<ObdProtocol.ProbeResult> = emptyList()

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
    private var pollJob: Job? = null
    private var scanTimeoutJob: Job? = null
    private var reconnectJob: Job? = null
    private var connectWatchdogJob: Job? = null
    private var pollCountWindow = 0
    private var pollWindowStartMs = System.currentTimeMillis()
    @Volatile private var currentPollHz = 0.0f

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
        pollJob?.cancel()
        reconnectJob?.cancel()
        promptDeferred?.complete("STOPPED")
        closeGattImmediate(sendDisconnect = true)
        scope.cancel()
    }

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

    fun forgetAndRescan() {
        if (stopped) return
        // Interrupt active polling/commands immediately before locking cmdMutex
        pollJob?.cancel()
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

    fun scanDtcs() {
        scope.launch {
            if (!isConnected) {
                onDtcResult(null, "OBD-II NOT CONNECTED")
                return@launch
            }
            val result = cmdMutex.withLock {
                if (!isConnected) return@withLock Pair<List<ObdProtocol.DtcEntry>?, String?>(null, "OBD-II NOT CONNECTED")
                if (!ensureHeader("7DF")) {
                    return@withLock Pair<List<ObdProtocol.DtcEntry>?, String?>(null, "CAN header switch failed")
                }
                val resp = sendAtCommand("03", 2500L)
                parserState.activeHeader = ""
                val parsed = ObdProtocol.parseDtcResponse(resp)
                if (parsed == null) {
                    Pair<List<ObdProtocol.DtcEntry>?, String?>(null, "ECU did not reply (${resp.take(24).ifBlank { "TIMEOUT" }})")
                } else {
                    Pair<List<ObdProtocol.DtcEntry>?, String?>(parsed, null)
                }
            }
            onDtcResult(result.first, result.second)
        }
    }

    fun clearDtcs() {
        scope.launch {
            if (!isConnected) {
                onDtcResult(null, "OBD-II NOT CONNECTED")
                return@launch
            }
            val err = cmdMutex.withLock {
                if (!isConnected) return@withLock "OBD-II NOT CONNECTED"
                if (!ensureHeader("7DF")) return@withLock "CAN header switch failed"
                val resp = sendAtCommand("04", 2500L)
                parserState.activeHeader = ""
                val upper = resp.uppercase(Locale.US)
                if (upper.contains("44") || upper.contains("OK")) {
                    null
                } else {
                    "Clear DTCs failed (${resp.take(24).ifBlank { "TIMEOUT" }})"
                }
            }
            if (err != null) {
                onDtcResult(null, err)
            } else {
                onDtcResult(emptyList(), null)
            }
        }
    }

    fun cancelProbe() {
        probeCancelRequested = true
    }

    fun runPidProbe(saveReportToDownloads: (String, String) -> String?) {
        if (!isProbing.compareAndSet(false, true)) return
        probeCancelRequested = false
        scope.launch {
            try {
                if (!isConnected) {
                    onProbeProgress(JSONObject().apply {
                        put("statusText", "NOT CONNECTED")
                        put("done", true)
                        put("error", "OBD-II adapter is not connected. Plug adapter into Defender with ignition ON and wait for green OBD-II badge.")
                        put("results", JSONArray())
                    })
                    return@launch
                }

                cmdMutex.withLock {
                    val results = mutableListOf<ObdProtocol.ProbeResult>()
                    val total = ObdProtocol.P400_PROBE_LIST.size

                    onProbeProgress(JSONObject().apply {
                        put("statusText", "INITIALIZING OBD-II...")
                        put("done", false)
                        put("results", JSONArray())
                    })

                    try {
                        for (initCmd in ObdProtocol.PROBE_INIT_CMDS) {
                            if (!isConnected) throw IllegalStateException("OBD-II disconnected during init")
                            sendAtCommand(initCmd, if (initCmd == "ATZ") 3000L else 1500L)
                            if (initCmd == "ATZ") delay(150L)
                        }

                        var activeHdr = ""
                        ObdProtocol.P400_PROBE_LIST.forEachIndexed { idx, spec ->
                            if (probeCancelRequested) throw IllegalStateException("Probe cancelled by user")
                            if (!isConnected) throw IllegalStateException("OBD-II disconnected at ${spec.command}")
                            if (spec.header != activeHdr) {
                                sendAtCommand("ATSH${spec.header}", 1200L)
                                // Explicitly set STN2120 CAN RX filter to TX+8 (required for non-7Ex modules like 761->769)
                                val rxHdr = String.format(Locale.US, "%03X", spec.header.toInt(16) + 8)
                                sendAtCommand("ATCRA$rxHdr", 1000L)
                                activeHdr = spec.header
                            }
                            val resp = sendAtCommand(spec.command, 1600L)
                            val st = ObdProtocol.classifyProbeResponse(spec.command, resp)
                            val displayResp = resp.replace('\n', ' ').replace(Regex("\\s+"), " ").trim()
                            results.add(
                                ObdProtocol.ProbeResult(
                                    module = spec.module,
                                    header = spec.header,
                                    command = spec.command,
                                    description = spec.description,
                                    status = st,
                                    rawResponse = displayResp
                                )
                            )
                            onProbeProgress(JSONObject().apply {
                                put("statusText", "PROBING ${idx + 1} / $total...")
                                put("done", false)
                                put("results", probeResultsToJsonArray(results))
                            })
                        }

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
                            put("hasTccmBaseline", lastTccmHits.isNotEmpty())
                            put("results", probeResultsToJsonArray(results))
                            put("reportJson", prettyJson)
                            put("savedPath", savedPath ?: "Copied in memory (tap COPY JSON REPORT)")
                        })
                    } catch (e: Exception) {
                        onProbeProgress(JSONObject().apply {
                            put("statusText", "ABORTED")
                            put("done", true)
                            put("hasTccmBaseline", lastTccmHits.isNotEmpty())
                            put("error", e.message ?: "Probe aborted due to BLE disconnect")
                            put("results", probeResultsToJsonArray(results))
                        })
                    } finally {
                        if (isConnected) {
                            for (c in listOf("ATCRA", "ATS0", "ATH0", "ATAT2")) {
                                sendAtCommand(c, 1000L)
                            }
                            parserState.activeHeader = ""
                        }
                    }
                }
            } finally {
                isProbing.set(false)
            }
        }
    }

    /**
     * Read-only Mode 22 discovery on TCCM (761 -> 769) + key TCM/ATCM status DIDs.
     * Step 1 (recheckHitsOnly = false): Scans ~1,321 DIDs in 4-HI and caches HITs.
     * Step 2 (recheckHitsOnly = true): Re-queries only cached HITs after shifting to 4-LO (~1s) and highlights diffs.
     */
    fun runTccmDiscovery(
        recheckHitsOnly: Boolean,
        saveReportToDownloads: (String, String) -> String?
    ) {
        if (!isProbing.compareAndSet(false, true)) return
        probeCancelRequested = false
        scope.launch {
            try {
                if (!isConnected) {
                    onProbeProgress(JSONObject().apply {
                        put("statusText", "NOT CONNECTED")
                        put("done", true)
                        put("hasTccmBaseline", lastTccmHits.isNotEmpty())
                        put("error", "OBD-II adapter is not connected. Plug adapter into Defender with ignition ON.")
                        put("results", JSONArray())
                    })
                    return@launch
                }

                val baselineHits = lastTccmHits
                if (recheckHitsOnly && baselineHits.isEmpty()) {
                    onProbeProgress(JSONObject().apply {
                        put("statusText", "NO BASELINE")
                        put("done", true)
                        put("hasTccmBaseline", false)
                        put("error", "Run SCAN TCCM (761) in 4-HI first, then shift to 4-LO and tap DIFF 4-HI / 4-LO.")
                        put("results", JSONArray())
                    })
                    return@launch
                }

                cmdMutex.withLock {
                    val specs = if (recheckHitsOnly) {
                        baselineHits.map { ObdProtocol.ProbeSpec(it.module, it.header, it.command, it.description) }
                    } else {
                        ObdProtocol.buildTccmScanList()
                    }
                    val total = specs.size
                    val hits = mutableListOf<ObdProtocol.ProbeResult>()

                    onProbeProgress(JSONObject().apply {
                        put("statusText", if (recheckHitsOnly) "DIFFING $total HITS..." else "INITIALIZING TCCM SCAN...")
                        put("done", false)
                        put("hasTccmBaseline", baselineHits.isNotEmpty())
                        put("results", JSONArray())
                    })

                    try {
                        for (initCmd in ObdProtocol.PROBE_INIT_CMDS + listOf("ATAT2")) {
                            if (probeCancelRequested) throw IllegalStateException("Scan cancelled")
                            if (!isConnected) throw IllegalStateException("OBD-II disconnected during init")
                            sendAtCommand(initCmd, if (initCmd == "ATZ") 3000L else 1500L)
                            if (initCmd == "ATZ") delay(150L)
                        }

                        var activeHdr = ""
                        specs.forEachIndexed { idx, spec ->
                            if (probeCancelRequested) throw IllegalStateException("Scan cancelled at ${idx + 1}/$total")
                            if (!isConnected) throw IllegalStateException("OBD-II disconnected at ${spec.command}")
                            if (spec.header != activeHdr) {
                                sendAtCommand("ATSH${spec.header}", 1200L)
                                val rxHdr = String.format(Locale.US, "%03X", spec.header.toInt(16) + 8)
                                sendAtCommand("ATCRA$rxHdr", 1000L)
                                activeHdr = spec.header
                            }
                            val resp = sendAtCommand(spec.command, 900L)
                            val st = ObdProtocol.classifyProbeResponse(spec.command, resp)
                            if (st == "HIT" || recheckHitsOnly) {
                                val displayResp = resp.replace('\n', ' ').replace(Regex("\\s+"), " ").trim()
                                hits.add(
                                    ObdProtocol.ProbeResult(
                                        module = spec.module,
                                        header = spec.header,
                                        command = spec.command,
                                        description = spec.description,
                                        status = st,
                                        rawResponse = displayResp
                                    )
                                )
                            }
                            if (st == "HIT" || (idx + 1) % 16 == 0 || idx + 1 == total) {
                                onProbeProgress(JSONObject().apply {
                                    put("statusText", "${if (recheckHitsOnly) "DIFF" else "TCCM"} ${idx + 1}/$total (${hits.size} HIT)")
                                    put("done", false)
                                    put("hasTccmBaseline", baselineHits.isNotEmpty())
                                    put("results", probeResultsToJsonArray(hits))
                                })
                            }
                        }

                        val isoUtc = SimpleDateFormat("yyyy-MM-dd'T'HH:mm:ss'Z'", Locale.US).apply {
                            timeZone = TimeZone.getTimeZone("UTC")
                        }.format(Date())
                        val fileTs = SimpleDateFormat("yyyyMMdd_HHmmss", Locale.US).format(Date())

                        if (!recheckHitsOnly) {
                            lastTccmHits = hits.toList()
                            val reportObj = JSONObject().apply {
                                put("mode", "tccm_761_full_scan")
                                put("timestamp_utc", isoUtc)
                                put("total_scanned", total)
                                put("hit_count", hits.size)
                                put("hits", probeResultsToJsonArray(hits))
                            }
                            val prettyJson = reportObj.toString(2)
                            val savedPath = saveReportToDownloads("DefenderL663_tccm_761_scan_$fileTs.json", prettyJson)
                            onProbeProgress(JSONObject().apply {
                                put("statusText", "TCCM DONE (${hits.size} HIT / $total) — Shift to 4-LO & tap DIFF")
                                put("done", true)
                                put("hasTccmBaseline", hits.isNotEmpty())
                                put("results", probeResultsToJsonArray(hits))
                                put("reportJson", prettyJson)
                                put("savedPath", savedPath ?: "Copied in memory (tap COPY JSON REPORT)")
                            })
                        } else {
                            val diffList = ObdProtocol.computeTccmDiff(baselineHits, hits)
                            val changedOnly = diffList.filter { it.status == "CHANGED" }
                            val reportObj = JSONObject().apply {
                                put("mode", "tccm_761_range_diff")
                                put("timestamp_utc", isoUtc)
                                put("changed_count", changedOnly.size)
                                put("changed", probeResultsToJsonArray(changedOnly))
                                put("baseline_hits", probeResultsToJsonArray(baselineHits))
                                put("latest_hits", probeResultsToJsonArray(hits))
                            }
                            val prettyJson = reportObj.toString(2)
                            val savedPath = saveReportToDownloads("DefenderL663_tccm_761_diff_$fileTs.json", prettyJson)
                            onProbeProgress(JSONObject().apply {
                                put("statusText", "DIFF DONE (${changedOnly.size} CHANGED / ${hits.size} HITS)")
                                put("done", true)
                                put("hasTccmBaseline", true)
                                put("results", probeResultsToJsonArray(diffList))
                                put("reportJson", prettyJson)
                                put("savedPath", savedPath ?: "Copied in memory (tap COPY JSON REPORT)")
                            })
                        }
                    } catch (e: Exception) {
                        if (!recheckHitsOnly && hits.isNotEmpty()) {
                            lastTccmHits = hits.toList()
                        }
                        onProbeProgress(JSONObject().apply {
                            put("statusText", if (probeCancelRequested) "CANCELLED (${hits.size} HIT)" else "ABORTED")
                            put("done", true)
                            put("hasTccmBaseline", lastTccmHits.isNotEmpty())
                            put("error", e.message ?: "TCCM scan aborted")
                            put("results", probeResultsToJsonArray(hits))
                        })
                    } finally {
                        if (isConnected) {
                            for (c in listOf("ATCRA", "ATS0", "ATH0", "ATAT2")) {
                                sendAtCommand(c, 1000L)
                            }
                            parserState.activeHeader = ""
                        }
                    }
                }
            } finally {
                isProbing.set(false)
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
                pollJob?.cancel()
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
        startPollingLoop(g)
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

    private suspend fun ensureHeader(hdr: String): Boolean {
        if (parserState.activeHeader == hdr) return true
        val resp = sendAtCommand("ATSH$hdr", 1000L)
        if (resp.contains("OK", ignoreCase = true)) {
            val craResp = if (hdr.equals("7DF", ignoreCase = true)) {
                sendAtCommand("ATCRA", 800L)
            } else {
                val rxHdr = String.format(Locale.US, "%03X", (hdr.toInt(16) + 8) and 0x7FF)
                sendAtCommand("ATCRA$rxHdr", 800L)
            }
            if (craResp.contains("OK", ignoreCase = true)) {
                parserState.activeHeader = hdr
                return true
            }
        }
        parserState.activeHeader = ""
        return false
    }

    private suspend fun runInitSequence(): Boolean {
        var sawOk = false
        for (c in ObdProtocol.INIT_CMDS) {
            if (gatt == null) return false
            val resp = sendAtCommand(c, if (c == "ATZ") 3000L else 1200L)
            if (c == "ATZ") {
                delay(150L)
            } else if (resp.contains("OK", ignoreCase = true)) {
                sawOk = true
            }
            if (resp == "STOPPED") return false
        }
        parserState.activeHeader = ""
        return sawOk
    }

    private fun startPollingLoop(targetGatt: BluetoothGatt) {
        pollJob?.cancel()
        pollJob = scope.launch {
            val initOk = cmdMutex.withLock { runInitSequence() }
            if (!initOk || gatt !== targetGatt) {
                Log.w(TAG, "STN2120 init sequence did not acknowledge OK — reconnecting")
                closeGattClean(sendDisconnect = true)
                statusText = "NO OBD"
                infoLine = "OBD-II init failed — retrying..."
                onTelemetryUpdated()
                scheduleReconnect(2500L)
                return@launch
            }

            isConnected = true
            statusText = "OBD-II"
            infoLine = "OBD-II ready"
            onTelemetryUpdated()

            var cycle = 0
            var consecutiveFails = 0
            pollCountWindow = 0
            pollWindowStartMs = System.currentTimeMillis()

            while (isActive && isConnected && gatt === targetGatt) {
                var cycleHits = 0
                for (slot in ObdProtocol.PollSlot.entries) {
                    if (!isActive || !isConnected || gatt !== targetGatt) break
                    if (slot == ObdProtocol.PollSlot.BARO && parserState.baroValid && (cycle % 20 != 0)) {
                        continue
                    }
                    val ok = cmdMutex.withLock {
                        if (!isConnected || gatt !== targetGatt) return@withLock false
                        if (!ensureHeader(slot.canHeader)) return@withLock false
                        val resp = sendAtCommand(slot.command, 1000L)
                        ObdProtocol.parsePollResponse(parserState, slot, resp)
                    }
                    if (ok) {
                        cycleHits++
                        pollCountWindow++
                        consecutiveFails = 0
                    } else {
                        consecutiveFails++
                    }
                }

                // Push fast gauges right away on cycle 0 so dials light up before extended scan completes
                if (cycle == 0 && cycleHits > 0) {
                    onTelemetryUpdated()
                }

                // Tiered extended Chassis & 48V MHEV Health polling (skipped if cycleHits == 0 so IGN OFF doesn't stall)
                if (isActive && isConnected && gatt === targetGatt && cycleHits > 0 && consecutiveFails < IGN_OFF_FAIL_THRESHOLD) {
                    val runMed = (cycle == 0 || cycle % 4 == 0)
                    val runSlow = (cycle == 0 || cycle % 10 == 0)
                    for (ex in ObdProtocol.ExtPollSlot.entries) {
                        if (!isActive || !isConnected || gatt !== targetGatt) break
                        if ((ex.tier == 1 && !runMed) || (ex.tier == 2 && !runSlow)) continue
                        val exOk = cmdMutex.withLock {
                            if (!isConnected || gatt !== targetGatt) return@withLock false
                            if (!ensureHeader(ex.canHeader)) return@withLock false
                            val resp = sendAtCommand(ex.command, 1000L)
                            ObdProtocol.parseExtPollResponse(parserState, ex, resp)
                        }
                        if (exOk) pollCountWindow++
                    }
                }
                cycle++

                if (consecutiveFails >= IGN_OFF_FAIL_THRESHOLD) {
                    clearAllMetricValidity()
                    statusText = "IGN OFF"
                    infoLine = "OBD-II connected — ignition off"
                    onTelemetryUpdated()
                    delay(2000L)
                    cmdMutex.withLock {
                        if (isConnected && gatt === targetGatt) {
                            runInitSequence()
                        }
                    }
                    consecutiveFails = IGN_OFF_FAIL_THRESHOLD - 4
                    continue
                }

                if (cycleHits > 0 && statusText != "OBD-II") {
                    statusText = "OBD-II"
                }

                val now = System.currentTimeMillis()
                val elapsed = now - pollWindowStartMs
                if (elapsed >= 2000L) {
                    currentPollHz = (pollCountWindow * 1000.0f) / elapsed.toFloat()
                    pollCountWindow = 0
                    pollWindowStartMs = now
                    infoLine = String.format(Locale.US, "OBD-II • %.1f PID/s", currentPollHz)
                }
                onTelemetryUpdated()
                delay(40L)
            }
        }
    }
}
