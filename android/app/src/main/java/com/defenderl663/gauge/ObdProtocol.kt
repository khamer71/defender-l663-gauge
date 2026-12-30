package com.defenderl663.gauge

import java.util.Locale
import java.util.concurrent.ConcurrentHashMap

/**
 * Pure-Kotlin port of firmware/main/obd_protocol.c and tools/p400_pid_probe.py.
 * Kept free of Android framework dependencies so JVM unit tests run directly in CI.
 */
object ObdProtocol {

    val INIT_CMDS: List<String> = listOf(
        "ATZ",    // Reset STN2120
        "ATE0",   // Echo off
        "ATL0",   // Linefeeds off
        "ATS0",   // Spaces off for compact parsing
        "ATH0",   // Headers off for Mode 01/22 replies
        "ATCAF1", // CAN Auto Formatting ON
        "ATSP6",  // ISO 15765-4 CAN 11-bit 500 kbps (L663 HS-CAN)
        "ATAT2"   // Aggressive adaptive timing
    )

    val PROBE_INIT_CMDS: List<String> = listOf(
        "ATZ", "ATE0", "ATL0", "ATS1", "ATH1", "ATCAF1", "ATSP6"
    )

    enum class PollSlot(
        val canHeader: String,
        val command: String,
        val metricKey: String
    ) {
        COOLANT("7E0", "01051", "coolant"),
        BARO("7E0", "01331", "boost"),
        MAP("7E0", "010B1", "boost"),
        IAT("7E0", "010F1", "iat"),
        ENGINE_LOAD("7E0", "01041", "load"),
        BATT_12V("7E0", "01421", "volt"),
        JLR_OIL_TEMP("7E0", "2203F4", "oil"),
        JLR_TRANS_TEMP("7E1", "221E1C", "trans"),
        JLR_MHEV_SOC("7E4", "224903", "mhev")
    }

    data class ProbeSpec(
        val module: String,
        val header: String,
        val command: String,
        val description: String
    )

    data class ProbeResult(
        val module: String,
        val header: String,
        val command: String,
        val description: String,
        val status: String,
        val rawResponse: String
    )

    data class DtcEntry(
        val code: String,
        val desc: String
    )

    class ParserState {
        @Volatile var baroKpa: Float = 101.325f
        @Volatile var baroValid: Boolean = false
        @Volatile var activeHeader: String = ""
        val values: MutableMap<String, Float> = ConcurrentHashMap()
        val valid: MutableMap<String, Boolean> = ConcurrentHashMap()
    }

    val P400_PROBE_LIST: List<ProbeSpec> = listOf(
        ProbeSpec("ECM", "7E0", "0100", "Mode 01 Supported PIDs 01-20"),
        ProbeSpec("ECM", "7E0", "0120", "Mode 01 Supported PIDs 21-40"),
        ProbeSpec("ECM", "7E0", "0140", "Mode 01 Supported PIDs 41-60"),
        ProbeSpec("ECM", "7E0", "0105", "Coolant Temp"),
        ProbeSpec("ECM", "7E0", "0133", "Barometric Pressure"),
        ProbeSpec("ECM", "7E0", "010B", "Intake Manifold Absolute Pressure"),
        ProbeSpec("ECM", "7E0", "010F", "Intake Air Temp"),
        ProbeSpec("ECM", "7E0", "0104", "Calculated Engine Load"),
        ProbeSpec("ECM", "7E0", "0142", "Control Module 12V Voltage"),
        ProbeSpec("ECM", "7E0", "015C", "SAE Standard Engine Oil Temp (if supported)"),
        ProbeSpec("ECM", "7E0", "2203F4", "JLR Candidate: Engine Oil Temp #1"),
        ProbeSpec("ECM", "7E0", "22F45C", "JLR Candidate: Engine Oil Temp #2 (UDS mirror of 015C)"),
        ProbeSpec("ECM", "7E0", "220523", "JLR Candidate: Engine Oil Temp #3"),
        ProbeSpec("TCM", "7E1", "221E1C", "JLR/ZF 8HP Candidate: Trans Fluid Temp #1"),
        ProbeSpec("TCM", "7E1", "221940", "JLR/ZF 8HP Candidate: Trans Fluid Temp #2"),
        ProbeSpec("TCM", "7E1", "223B01", "JLR/ZF 8HP Candidate: Trans Fluid Temp #3"),
        ProbeSpec("BECM", "7E4", "224903", "JLR MHEV Candidate: 48V Battery SOC #1"),
        ProbeSpec("BECM", "7E4", "224801", "JLR MHEV Candidate: 48V Battery SOC #2"),
        ProbeSpec("BECM", "7E4", "22DD01", "JLR MHEV Candidate: 48V Pack Voltage / Status"),
        ProbeSpec("TCCM", "761", "22F188", "TCCM (Center Diff) Presence / ECU SW ID"),
        ProbeSpec("TCCM", "761", "223903", "JLR TCCM Candidate: Center Diff / Transfer Case Temp #1"),
        ProbeSpec("TCCM", "761", "22390A", "JLR TCCM Candidate: Center Diff Clutch Temp / Thermal Load #2"),
        ProbeSpec("TCCM", "761", "223904", "JLR TCCM Candidate: Center Diff Lock % / Clutch Torque"),
        ProbeSpec("TCCM", "761", "223901", "JLR TCCM Candidate: Transfer Case Range State (High/Low)"),
        ProbeSpec("TCCM", "761", "222B01", "JLR TCCM Candidate: Center Diff Status / Temp Alt"),
        ProbeSpec("TCCM2", "7E3", "22F188", "Alt Powertrain/TCCM (7E3) Presence / ECU SW ID"),
        ProbeSpec("RDCM", "762", "22F188", "RDCM (Rear E-Diff) Presence / ECU SW ID"),
        ProbeSpec("RDCM", "762", "223913", "JLR RDCM Candidate: Rear Diff Clutch Temp"),
        ProbeSpec("RDCM", "762", "223914", "JLR RDCM Candidate: Rear Diff Lock %"),
        ProbeSpec("ATCM", "792", "22F188", "ATCM (Terrain Response / 4x4i) Presence / ECU SW ID"),
        ProbeSpec("ABS", "760", "22F188", "ABS/DSC Chassis Gateway Sanity Ping / ECU SW ID")
    )

    private val HARD_ERRORS = listOf("NO DATA", "ERROR", "UNABLE", "STOPPED", "TIMEOUT", "?")
    private val ISOTP_FRAME_REGEX = Regex("(^|[\\r\\n])\\s*[0-9A-Fa-f]:")

    private val KNOWN_DTCS: Map<String, String> = mapOf(
        "P0118" to "Engine Coolant Temp Sensor High",
        "P0128" to "Coolant Thermostat Below Regulating Temp",
        "P0171" to "System Too Lean (Bank 1)",
        "P0174" to "System Too Lean (Bank 2)",
        "P0217" to "Engine Coolant Over-Temperature Condition",
        "P0218" to "Transmission Fluid Over-Temperature",
        "P0299" to "Turbo/Supercharger Underboost Condition",
        "P0300" to "Random/Multiple Cylinder Misfire Detected",
        "P0562" to "System Voltage Low",
        "P0563" to "System Voltage High",
        "P0711" to "Trans Fluid Temp Sensor Range/Performance",
        "P0A7F" to "48V MHEV Hybrid Battery Pack Deterioration",
        "U0100" to "Lost Communication With ECM/PCM",
        "U0101" to "Lost Communication With TCM (ZF 8HP)",
        "U0121" to "Lost Communication With ABS Control Module"
    )

    private fun hexNibble(c: Char): Int = when (c) {
        in '0'..'9' -> c - '0'
        in 'A'..'F' -> c - 'A' + 10
        in 'a'..'f' -> c - 'a' + 10
        else -> -1
    }

    private fun cToF(c: Float): Float = c * 9.0f / 5.0f + 32.0f

    internal fun extractLineHexBytes(rawLine: String): IntArray {
        var s = rawLine.trim { it == ' ' || it == '\t' || it == '>' }
        if (s.isEmpty()) return IntArray(0)

        // Strip ISO-TP frame index prefix like "0:" / "1:"
        if (s.length >= 2 && hexNibble(s[0]) >= 0 && s[1] == ':') {
            s = s.substring(2).trimStart(' ', '\t')
            if (s.isEmpty()) return IntArray(0)
        }

        // Strip optional spaced 11-bit CAN ID prefix like "7E8 03 41 05 88"
        if (s.length >= 4 &&
            hexNibble(s[0]) >= 0 && hexNibble(s[1]) >= 0 && hexNibble(s[2]) >= 0 &&
            (s[3] == ' ' || s[3] == '\t')
        ) {
            s = s.substring(4).trimStart(' ', '\t')
        }

        val clean = StringBuilder(s.length)
        for (ch in s) {
            if (ch == ' ' || ch == '\t' || ch == '>') continue
            if (hexNibble(ch) < 0) return IntArray(0)
            clean.append(ch)
        }

        // Reject standalone odd-nibble lines (e.g. 3-hex-char ISO-TP length "00E")
        if (clean.length < 2 || clean.length % 2 != 0) return IntArray(0)

        val out = IntArray(clean.length / 2)
        for (i in out.indices) {
            val hi = hexNibble(clean[i * 2])
            val lo = hexNibble(clean[i * 2 + 1])
            out[i] = (hi shl 4) or lo
        }
        return out
    }

    /**
     * Returns true if a single frame is UDS 0x7F <sid> 0x78 (requestCorrectlyReceived-ResponsePending).
     * JLR ECUs (especially TCM 7E1 / BECM 7E4) frequently emit 7F 22 78 immediately before the real 62 ... payload.
     */
    private fun isUdsResponsePending(bytes: IntArray): Boolean {
        if (bytes.size >= 3 && bytes[0] == 0x7F && bytes[2] == 0x78) return true
        if (bytes.size >= 4 && bytes[0] <= 0x07 && bytes[1] == 0x7F && bytes[3] == 0x78) return true
        return false
    }

    private fun isUdsHardNegativeResponse(bytes: IntArray): Boolean {
        if (bytes.size >= 3 && bytes[0] == 0x7F && bytes[2] != 0x78) return true
        if (bytes.size >= 4 && bytes[0] <= 0x07 && bytes[1] == 0x7F && bytes[3] != 0x78) return true
        return false
    }

    /**
     * Extracts hex bytes across valid hex lines, skipping UDS 7F <sid> 78 ResponsePending frames.
     * When `abortOnNegative` is true, any terminal UDS 7F negative frame immediately rejects the reply.
     */
    internal fun extractHexBytes(raw: String, abortOnNegative: Boolean = true): IntArray {
        val upper = raw.uppercase(Locale.US)
        if (upper.contains("NO DATA") || upper.contains("ERROR") ||
            upper.contains("UNABLE") || upper.contains("STOPPED")
        ) {
            return IntArray(0)
        }
        val list = ArrayList<Int>(32)
        for (line in raw.split('\r', '\n')) {
            val lineBytes = extractLineHexBytes(line)
            if (lineBytes.isEmpty()) continue
            if (isUdsResponsePending(lineBytes)) continue
            if (isUdsHardNegativeResponse(lineBytes)) {
                if (abortOnNegative) return IntArray(0)
                continue
            }
            for (b in lineBytes) list.add(b)
        }
        return list.toIntArray()
    }

    private fun findSeq(buf: IntArray, vararg pat: Int): Int {
        if (buf.size < pat.size) return -1
        outer@ for (i in 0..(buf.size - pat.size)) {
            for (j in pat.indices) {
                if (buf[i + j] != pat[j]) continue@outer
            }
            return i
        }
        return -1
    }

    fun parsePollResponse(state: ParserState, slot: PollSlot, rawResp: String): Boolean {
        val bytes = extractHexBytes(rawResp)
        if (bytes.size < 3) return false

        return when (slot) {
            PollSlot.COOLANT -> {
                val idx = findSeq(bytes, 0x41, 0x05)
                if (idx < 0 || idx + 3 > bytes.size) return false
                state.values["coolant"] = cToF(bytes[idx + 2].toFloat() - 40.0f)
                state.valid["coolant"] = true
                true
            }
            PollSlot.BARO -> {
                val idx = findSeq(bytes, 0x41, 0x33)
                if (idx < 0 || idx + 3 > bytes.size) return false
                state.baroKpa = bytes[idx + 2].toFloat()
                state.baroValid = true
                true
            }
            PollSlot.MAP -> {
                val idx = findSeq(bytes, 0x41, 0x0B)
                if (idx < 0 || idx + 3 > bytes.size) return false
                val mapKpa = bytes[idx + 2].toFloat()
                state.values["boost"] = (mapKpa - state.baroKpa) * 0.14503774f
                state.valid["boost"] = true
                true
            }
            PollSlot.IAT -> {
                val idx = findSeq(bytes, 0x41, 0x0F)
                if (idx < 0 || idx + 3 > bytes.size) return false
                state.values["iat"] = cToF(bytes[idx + 2].toFloat() - 40.0f)
                state.valid["iat"] = true
                true
            }
            PollSlot.ENGINE_LOAD -> {
                val idx = findSeq(bytes, 0x41, 0x04)
                if (idx < 0 || idx + 3 > bytes.size) return false
                state.values["load"] = (bytes[idx + 2].toFloat() * 100.0f) / 255.0f
                state.valid["load"] = true
                true
            }
            PollSlot.BATT_12V -> {
                val idx = findSeq(bytes, 0x41, 0x42)
                if (idx < 0 || idx + 4 > bytes.size) return false
                val mv = (bytes[idx + 2] shl 8) or bytes[idx + 3]
                state.values["volt"] = mv.toFloat() / 1000.0f
                state.valid["volt"] = true
                true
            }
            PollSlot.JLR_OIL_TEMP -> {
                val idx = findSeq(bytes, 0x62, 0x03, 0xF4)
                if (idx < 0 || idx + 4 > bytes.size) return false
                val degC = if (idx + 5 <= bytes.size) {
                    val raw16 = (bytes[idx + 3] shl 8) or bytes[idx + 4]
                    (raw16.toFloat() * 0.1f) - 40.0f
                } else {
                    bytes[idx + 3].toFloat() - 40.0f
                }
                state.values["oil"] = cToF(degC)
                state.valid["oil"] = true
                true
            }
            PollSlot.JLR_TRANS_TEMP -> {
                val idx = findSeq(bytes, 0x62, 0x1E, 0x1C)
                if (idx < 0 || idx + 4 > bytes.size) return false
                state.values["trans"] = cToF(bytes[idx + 3].toFloat() - 40.0f)
                state.valid["trans"] = true
                true
            }
            PollSlot.JLR_MHEV_SOC -> {
                val idx = findSeq(bytes, 0x62, 0x49, 0x03)
                if (idx < 0 || idx + 4 > bytes.size) return false
                state.values["mhev"] = (bytes[idx + 3].toFloat() * 100.0f) / 255.0f
                state.valid["mhev"] = true
                true
            }
        }
    }

    fun decodeDtcBytes(b0: Int, b1: Int): String? {
        if (b0 == 0 && b1 == 0) return null
        val prefixes = charArrayOf('P', 'C', 'B', 'U')
        val p = prefixes[(b0 shr 6) and 0x03]
        val d1 = (b0 shr 4) and 0x03
        val d2 = b0 and 0x0F
        val d3 = (b1 shr 4) and 0x0F
        val d4 = b1 and 0x0F
        return String.format(Locale.US, "%c%d%X%X%X", p, d1, d2, d3, d4)
    }

    fun lookupDtcDescription(code: String): String =
        KNOWN_DTCS[code] ?: "Active ECU Fault Code"

    private fun parseDtcFrameBytes(bytes: IntArray, out: MutableList<DtcEntry>): Boolean {
        if (bytes.isEmpty() || isUdsHardNegativeResponse(bytes) || isUdsResponsePending(bytes)) return false
        val idx = findSeq(bytes, 0x43)
        if (idx < 0) return false
        var pos = idx + 1
        if (pos < bytes.size && ((bytes.size - pos) % 2 == 1)) {
            pos++ // Skip CAN DTC count byte
        }
        while (pos + 1 < bytes.size && out.size < 8) {
            val code = decodeDtcBytes(bytes[pos], bytes[pos + 1])
            if (code != null && out.none { it.code == code }) {
                out.add(DtcEntry(code, lookupDtcDescription(code)))
            }
            pos += 2
        }
        return true
    }

    fun parseDtcResponse(rawResp: String): List<DtcEntry>? {
        val upper = rawResp.uppercase(Locale.US)
        if (upper.contains("NO DATA") || upper.contains("ERROR") ||
            upper.contains("UNABLE") || upper.contains("STOPPED")
        ) {
            return null
        }
        val out = mutableListOf<DtcEntry>()
        if (ISOTP_FRAME_REGEX.containsMatchIn(rawResp)) {
            val bytes = extractHexBytes(rawResp, abortOnNegative = false)
            return if (parseDtcFrameBytes(bytes, out)) out else null
        }
        var anyValid = false
        for (line in rawResp.split('\r', '\n')) {
            val bytes = extractLineHexBytes(line)
            if (parseDtcFrameBytes(bytes, out)) anyValid = true
        }
        return if (anyValid) out else null
    }

    fun classifyProbeResponse(pid: String, resp: String): String {
        if (resp.isBlank()) return "MISS"
        val upper = resp.uppercase(Locale.US)
        if (HARD_ERRORS.any { upper.contains(it) }) return "MISS"

        val cmd = pid.trim().uppercase(Locale.US).replace(" ", "")
        val expectedPrefix = when {
            cmd.startsWith("01") && cmd.length >= 4 ->
                intArrayOf(0x41, cmd.substring(2, 4).toInt(16))
            cmd.startsWith("22") && cmd.length >= 6 ->
                intArrayOf(0x62, cmd.substring(2, 4).toInt(16), cmd.substring(4, 6).toInt(16))
            else -> IntArray(0)
        }

        // Parse per-line so 7F <sid> 78 ResponsePending or 7F <sid> 31 lines are filtered cleanly
        val bytes = extractHexBytes(resp)
        if (bytes.size < 3) return "MISS"
        if (expectedPrefix.isNotEmpty()) {
            val idx = findSeq(bytes, *expectedPrefix)
            return if (idx >= 0 && idx + expectedPrefix.size < bytes.size) "HIT" else "MISS"
        }
        return "HIT"
    }
}
