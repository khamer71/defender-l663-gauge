package com.defenderl663.gauge

import kotlinx.coroutines.delay
import org.json.JSONArray
import org.json.JSONObject
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import java.util.TimeZone
import java.util.concurrent.atomic.AtomicBoolean

/**
 * Interactive on-vehicle diagnostic prober:
 * - 48-PID Defender L663 P400 discovery suite (`runPidProbe`)
 * - 1,321-DID TCCM (761 -> 769) + drivetrain baseline scan and 4-HI / 4-LO diff runner (`runTccmDiscovery`)
 * - JSON report formatting & Downloads export callback handling
 */
internal class ObdDiagnosticProber(
    private val transport: ObdCommandTransport,
    private val onProbeProgress: (JSONObject) -> Unit
) {
    private val isProbing = AtomicBoolean(false)
    @Volatile private var probeCancelRequested = false
    @Volatile private var lastTccmHits: List<ObdProtocol.ProbeResult> = emptyList()

    fun cancelProbe() {
        probeCancelRequested = true
    }

    /**
     * Fast (~1s) raw Mode 22 signal snapshot for the guided DEV tab workflow.
     * Reuses the active live CAN session without an ATZ reset so all targeted drivetrain,
     * air suspension, terrain, and TCCM DIDs capture cleanly in a single burst.
     */
    fun runFastSignalSnapshot(onResult: (JSONObject) -> Unit) {
        if (!isProbing.compareAndSet(false, true)) {
            onResult(JSONObject().apply {
                put("ok", false)
                put("error", "Another OBD probe or snapshot is already running.")
            })
            return
        }
        probeCancelRequested = false
        transport.launchIo {
            try {
                if (!transport.isConnected) {
                    onResult(JSONObject().apply {
                        put("ok", false)
                        put(
                            "error",
                            "OBD-II adapter is not connected. Wait for green OBD-II badge before capturing."
                        )
                    })
                    return@launchIo
                }

                transport.withCommandLock {
                    val startMs = System.currentTimeMillis()
                    val didsArr = JSONArray()
                    try {
                        transport.sendCommand("ATS1", 900L)
                        transport.sendCommand("ATH1", 900L)

                        var activeHdr = ""
                        for (spec in ObdProtocol.SIGNAL_SNAPSHOT_LIST) {
                            if (probeCancelRequested) throw IllegalStateException("Snapshot cancelled")
                            if (!transport.isConnected) {
                                throw IllegalStateException("OBD-II disconnected at ${spec.command}")
                            }
                            if (spec.header != activeHdr) {
                                selectProbeHeader(spec.header)
                                activeHdr = spec.header
                            }
                            val resp = transport.sendCommand(spec.command, 700L)
                            val st = ObdProtocol.classifyProbeResponse(spec.command, resp)
                            val payloadHex = ObdProtocol.extractDidPayloadHex(spec.command, resp)
                            didsArr.put(JSONObject().apply {
                                put("module", spec.module)
                                put("header", spec.header)
                                put("command", spec.command)
                                put("description", spec.description)
                                put("status", st)
                                put("payload_hex", payloadHex)
                                put("raw_response", normalizeDisplayResponse(resp))
                            })
                        }

                        val (isoUtc, _) = currentReportTimestamps()
                        val elapsedMs = System.currentTimeMillis() - startMs
                        onResult(JSONObject().apply {
                            put("ok", true)
                            put("timestamp_utc", isoUtc)
                            put("duration_ms", elapsedMs)
                            put("device_name", transport.connectedDeviceName ?: "OBDLink CX")
                            put("dids", didsArr)
                        })
                    } catch (e: Exception) {
                        onResult(JSONObject().apply {
                            put("ok", false)
                            put("error", e.message ?: "Fast signal snapshot failed")
                        })
                    } finally {
                        restoreLiveSession()
                    }
                }
            } finally {
                isProbing.set(false)
            }
        }
    }

    fun runPidProbe(saveReportToDownloads: (String, String) -> String?) {
        if (!isProbing.compareAndSet(false, true)) return
        probeCancelRequested = false
        transport.launchIo {
            try {
                if (!transport.isConnected) {
                    onProbeProgress(JSONObject().apply {
                        put("statusText", "NOT CONNECTED")
                        put("done", true)
                        put(
                            "error",
                            "OBD-II adapter is not connected. Plug adapter into Defender with ignition ON and wait for green OBD-II badge."
                        )
                        put("results", JSONArray())
                    })
                    return@launchIo
                }

                transport.withCommandLock {
                    val results = mutableListOf<ObdProtocol.ProbeResult>()
                    val total = ObdProtocol.P400_PROBE_LIST.size

                    onProbeProgress(JSONObject().apply {
                        put("statusText", "INITIALIZING OBD-II...")
                        put("done", false)
                        put("results", JSONArray())
                    })

                    try {
                        initProbeSession()

                        var activeHdr = ""
                        ObdProtocol.P400_PROBE_LIST.forEachIndexed { idx, spec ->
                            if (probeCancelRequested) throw IllegalStateException("Probe cancelled by user")
                            if (!transport.isConnected) throw IllegalStateException("OBD-II disconnected at ${spec.command}")
                            if (spec.header != activeHdr) {
                                selectProbeHeader(spec.header)
                                activeHdr = spec.header
                            }
                            val resp = transport.sendCommand(spec.command, 1600L)
                            val st = ObdProtocol.classifyProbeResponse(spec.command, resp)
                            results.add(
                                ObdProtocol.ProbeResult(
                                    module = spec.module,
                                    header = spec.header,
                                    command = spec.command,
                                    description = spec.description,
                                    status = st,
                                    rawResponse = normalizeDisplayResponse(resp)
                                )
                            )
                            onProbeProgress(JSONObject().apply {
                                put("statusText", "PROBING ${idx + 1} / $total...")
                                put("done", false)
                                put("results", probeResultsToJsonArray(results))
                            })
                        }

                        val (isoUtc, fileTs) = currentReportTimestamps()
                        val prettyJson = buildPidProbeReportJson(isoUtc, results)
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
                        restoreLiveSession()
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
        transport.launchIo {
            try {
                if (!transport.isConnected) {
                    onProbeProgress(JSONObject().apply {
                        put("statusText", "NOT CONNECTED")
                        put("done", true)
                        put("hasTccmBaseline", lastTccmHits.isNotEmpty())
                        put("error", "OBD-II adapter is not connected. Plug adapter into Defender with ignition ON.")
                        put("results", JSONArray())
                    })
                    return@launchIo
                }

                val baselineHits = lastTccmHits
                if (recheckHitsOnly && baselineHits.isEmpty()) {
                    onProbeProgress(JSONObject().apply {
                        put("statusText", "NO BASELINE")
                        put("done", true)
                        put("hasTccmBaseline", false)
                        put(
                            "error",
                            "Run SCAN TCCM (761) in 4-HI first, then shift to 4-LO and tap DIFF 4-HI / 4-LO."
                        )
                        put("results", JSONArray())
                    })
                    return@launchIo
                }

                transport.withCommandLock {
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
                        initProbeSession(extraCmds = listOf("ATAT2"), checkCancel = true)

                        var activeHdr = ""
                        specs.forEachIndexed { idx, spec ->
                            if (probeCancelRequested) throw IllegalStateException("Scan cancelled at ${idx + 1}/$total")
                            if (!transport.isConnected) throw IllegalStateException("OBD-II disconnected at ${spec.command}")
                            if (spec.header != activeHdr) {
                                selectProbeHeader(spec.header)
                                activeHdr = spec.header
                            }
                            val resp = transport.sendCommand(spec.command, 900L)
                            val st = ObdProtocol.classifyProbeResponse(spec.command, resp)
                            if (st == "HIT" || recheckHitsOnly) {
                                hits.add(
                                    ObdProtocol.ProbeResult(
                                        module = spec.module,
                                        header = spec.header,
                                        command = spec.command,
                                        description = spec.description,
                                        status = st,
                                        rawResponse = normalizeDisplayResponse(resp)
                                    )
                                )
                            }
                            if (st == "HIT" || (idx + 1) % 16 == 0 || idx + 1 == total) {
                                onProbeProgress(JSONObject().apply {
                                    put(
                                        "statusText",
                                        "${if (recheckHitsOnly) "DIFF" else "TCCM"} ${idx + 1}/$total (${hits.size} HIT)"
                                    )
                                    put("done", false)
                                    put("hasTccmBaseline", baselineHits.isNotEmpty())
                                    put("results", probeResultsToJsonArray(hits))
                                })
                            }
                        }

                        val (isoUtc, fileTs) = currentReportTimestamps()

                        if (!recheckHitsOnly) {
                            lastTccmHits = hits.toList()
                            val prettyJson = buildTccmScanReportJson(isoUtc, total, hits)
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
                            val prettyJson = buildTccmDiffReportJson(isoUtc, changedOnly, baselineHits, hits)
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
                        restoreLiveSession()
                    }
                }
            } finally {
                isProbing.set(false)
            }
        }
    }

    private suspend fun initProbeSession(
        extraCmds: List<String> = emptyList(),
        checkCancel: Boolean = false
    ) {
        for (initCmd in ObdProtocol.PROBE_INIT_CMDS + extraCmds) {
            if (checkCancel && probeCancelRequested) throw IllegalStateException("Scan cancelled")
            if (!transport.isConnected) throw IllegalStateException("OBD-II disconnected during init")
            transport.sendCommand(initCmd, if (initCmd == "ATZ") 3000L else 1500L)
            if (initCmd == "ATZ") delay(150L)
        }
    }

    private suspend fun selectProbeHeader(header: String) {
        transport.sendCommand("ATSH$header", 1200L)
        // Explicitly set STN2120 CAN RX filter to TX+8 (required for non-7Ex modules like 761->769)
        val rxHdr = String.format(Locale.US, "%03X", header.toInt(16) + 8)
        transport.sendCommand("ATCRA$rxHdr", 1000L)
    }

    private suspend fun restoreLiveSession() {
        if (transport.isConnected) {
            for (c in listOf("ATCRA", "ATS0", "ATH0", "ATAT2")) {
                transport.sendCommand(c, 1000L)
            }
            transport.parserState.activeHeader = ""
        }
    }

    private fun normalizeDisplayResponse(resp: String): String =
        resp.replace('\n', ' ').replace(Regex("\\s+"), " ").trim()

    private fun currentReportTimestamps(): Pair<String, String> {
        val now = Date()
        val isoUtc = SimpleDateFormat("yyyy-MM-dd'T'HH:mm:ss'Z'", Locale.US).apply {
            timeZone = TimeZone.getTimeZone("UTC")
        }.format(now)
        val fileTs = SimpleDateFormat("yyyyMMdd_HHmmss", Locale.US).format(now)
        return isoUtc to fileTs
    }

    private fun buildPidProbeReportJson(
        isoUtc: String,
        results: List<ObdProtocol.ProbeResult>
    ): String = JSONObject().apply {
        put("timestamp_utc", isoUtc)
        put("device", JSONObject().apply {
            put("name", transport.connectedDeviceName ?: "OBDLink CX")
            put("address", transport.connectedDeviceAddress ?: "")
        })
        put("results", probeResultsToJsonArray(results))
    }.toString(2)

    private fun buildTccmScanReportJson(
        isoUtc: String,
        total: Int,
        hits: List<ObdProtocol.ProbeResult>
    ): String = JSONObject().apply {
        put("mode", "tccm_761_full_scan")
        put("timestamp_utc", isoUtc)
        put("total_scanned", total)
        put("hit_count", hits.size)
        put("hits", probeResultsToJsonArray(hits))
    }.toString(2)

    private fun buildTccmDiffReportJson(
        isoUtc: String,
        changedOnly: List<ObdProtocol.ProbeResult>,
        baselineHits: List<ObdProtocol.ProbeResult>,
        latestHits: List<ObdProtocol.ProbeResult>
    ): String = JSONObject().apply {
        put("mode", "tccm_761_range_diff")
        put("timestamp_utc", isoUtc)
        put("changed_count", changedOnly.size)
        put("changed", probeResultsToJsonArray(changedOnly))
        put("baseline_hits", probeResultsToJsonArray(baselineHits))
        put("latest_hits", probeResultsToJsonArray(latestHits))
    }.toString(2)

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
}
