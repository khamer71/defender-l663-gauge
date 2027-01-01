package com.defenderl663.gauge

import android.bluetooth.BluetoothGatt
import android.util.Log
import kotlinx.coroutines.Job
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive
import java.util.Locale

/**
 * Manages STN2120 session initialization, CAN header/RX-filter switching, continuous
 * fast-tier + tiered extended Chassis/48V polling, ignition-OFF recovery, and
 * functional-broadcast Mode 03/04 DTC reads and clears.
 */
internal class ObdLivePoller(
    private val transport: ObdCommandTransport,
    private val onDtcResult: (List<ObdProtocol.DtcEntry>?, String?) -> Unit
) {
    companion object {
        private const val TAG = "ObdLivePoller"
        private const val IGN_OFF_FAIL_THRESHOLD = 18
    }

    private var pollJob: Job? = null
    private var pollCountWindow = 0
    private var pollWindowStartMs = System.currentTimeMillis()
    @Volatile private var currentPollHz = 0.0f

    fun start(targetGatt: BluetoothGatt) {
        pollJob?.cancel()
        pollJob = transport.launchIo {
            val initOk = transport.withCommandLock { runInitSequence() }
            if (!initOk || !transport.isActiveGatt(targetGatt)) {
                Log.w(TAG, "STN2120 init sequence did not acknowledge OK — reconnecting")
                transport.onInitFailed()
                return@launchIo
            }

            transport.updateState(
                connected = true,
                status = "OBD-II",
                info = "OBD-II ready"
            )
            transport.notifyTelemetry()

            var cycle = 0
            var consecutiveFails = 0
            pollCountWindow = 0
            pollWindowStartMs = System.currentTimeMillis()

            while (isActive && transport.isConnected && transport.isActiveGatt(targetGatt)) {
                var cycleHits = 0
                for (slot in ObdProtocol.PollSlot.entries) {
                    if (!isActive || !transport.isConnected || !transport.isActiveGatt(targetGatt)) break
                    if (slot == ObdProtocol.PollSlot.BARO && transport.parserState.baroValid && (cycle % 20 != 0)) {
                        continue
                    }
                    val ok = transport.withCommandLock {
                        if (!transport.isConnected || !transport.isActiveGatt(targetGatt)) return@withCommandLock false
                        if (!ensureHeader(slot.canHeader)) return@withCommandLock false
                        val resp = transport.sendCommand(slot.command, 1000L)
                        ObdProtocol.parsePollResponse(transport.parserState, slot, resp)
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
                    transport.notifyTelemetry()
                }

                // Tiered extended Chassis & 48V MHEV Health polling (skipped if cycleHits == 0 so IGN OFF doesn't stall)
                if (isActive && transport.isConnected && transport.isActiveGatt(targetGatt) &&
                    cycleHits > 0 && consecutiveFails < IGN_OFF_FAIL_THRESHOLD
                ) {
                    val runMed = (cycle == 0 || cycle % 4 == 0)
                    val runSlow = (cycle == 0 || cycle % 10 == 0)
                    for (ex in ObdProtocol.ExtPollSlot.entries) {
                        if (!isActive || !transport.isConnected || !transport.isActiveGatt(targetGatt)) break
                        if ((ex.tier == 1 && !runMed) || (ex.tier == 2 && !runSlow)) continue
                        val exOk = transport.withCommandLock {
                            if (!transport.isConnected || !transport.isActiveGatt(targetGatt)) return@withCommandLock false
                            if (!ensureHeader(ex.canHeader)) return@withCommandLock false
                            val resp = transport.sendCommand(ex.command, 1000L)
                            ObdProtocol.parseExtPollResponse(transport.parserState, ex, resp)
                        }
                        if (exOk) pollCountWindow++
                    }
                }
                cycle++

                if (consecutiveFails >= IGN_OFF_FAIL_THRESHOLD) {
                    transport.clearAllMetricValidity()
                    transport.updateState(
                        status = "IGN OFF",
                        info = "OBD-II connected — ignition off"
                    )
                    transport.notifyTelemetry()
                    delay(2000L)
                    transport.withCommandLock {
                        if (transport.isConnected && transport.isActiveGatt(targetGatt)) {
                            runInitSequence()
                        }
                    }
                    consecutiveFails = IGN_OFF_FAIL_THRESHOLD - 4
                    continue
                }

                if (cycleHits > 0 && transport.statusText != "OBD-II") {
                    transport.updateState(status = "OBD-II")
                }

                val now = System.currentTimeMillis()
                val elapsed = now - pollWindowStartMs
                if (elapsed >= 2000L) {
                    currentPollHz = (pollCountWindow * 1000.0f) / elapsed.toFloat()
                    pollCountWindow = 0
                    pollWindowStartMs = now
                    transport.updateState(
                        info = String.format(Locale.US, "OBD-II • %.1f PID/s", currentPollHz)
                    )
                }
                transport.notifyTelemetry()
                delay(40L)
            }
        }
    }

    fun stop() {
        pollJob?.cancel()
    }

    fun scanDtcs() {
        transport.launchIo {
            if (!transport.isConnected) {
                onDtcResult(null, "OBD-II NOT CONNECTED")
                return@launchIo
            }
            val result: Pair<List<ObdProtocol.DtcEntry>?, String?> = transport.withCommandLock {
                if (!transport.isConnected) {
                    return@withCommandLock Pair(null, "OBD-II NOT CONNECTED")
                }
                if (!ensureHeader("7DF")) {
                    return@withCommandLock Pair(null, "CAN header switch failed")
                }
                val resp = transport.sendCommand("03", 2500L)
                transport.parserState.activeHeader = ""
                val parsed = ObdProtocol.parseDtcResponse(resp)
                if (parsed == null) {
                    Pair(null, "ECU did not reply (${resp.take(24).ifBlank { "TIMEOUT" }})")
                } else {
                    Pair(parsed, null)
                }
            }
            onDtcResult(result.first, result.second)
        }
    }

    fun clearDtcs() {
        transport.launchIo {
            if (!transport.isConnected) {
                onDtcResult(null, "OBD-II NOT CONNECTED")
                return@launchIo
            }
            val err: String? = transport.withCommandLock {
                if (!transport.isConnected) return@withCommandLock "OBD-II NOT CONNECTED"
                if (!ensureHeader("7DF")) return@withCommandLock "CAN header switch failed"
                val resp = transport.sendCommand("04", 2500L)
                transport.parserState.activeHeader = ""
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

    private suspend fun ensureHeader(hdr: String): Boolean {
        if (transport.parserState.activeHeader == hdr) return true
        val resp = transport.sendCommand("ATSH$hdr", 1000L)
        if (resp.contains("OK", ignoreCase = true)) {
            val craResp = if (hdr.equals("7DF", ignoreCase = true)) {
                transport.sendCommand("ATCRA", 800L)
            } else {
                val rxHdr = String.format(Locale.US, "%03X", (hdr.toInt(16) + 8) and 0x7FF)
                transport.sendCommand("ATCRA$rxHdr", 800L)
            }
            if (craResp.contains("OK", ignoreCase = true)) {
                transport.parserState.activeHeader = hdr
                return true
            }
        }
        transport.parserState.activeHeader = ""
        return false
    }

    private suspend fun runInitSequence(): Boolean {
        var sawOk = false
        for (c in ObdProtocol.INIT_CMDS) {
            if (!transport.hasActiveGatt()) return false
            val resp = transport.sendCommand(c, if (c == "ATZ") 3000L else 1200L)
            if (c == "ATZ") {
                delay(150L)
            } else if (resp.contains("OK", ignoreCase = true)) {
                sawOk = true
            }
            if (resp == "STOPPED") return false
        }
        transport.parserState.activeHeader = ""
        return sawOk
    }
}
