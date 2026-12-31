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
        JLR_OIL_TEMP("7E0", "015C1", "oil"),
        JLR_OIL_PRESSURE("7E0", "220415", "oilPress"),
        JLR_TRANS_TEMP("7E1", "221E69", "trans"),
        JLR_TQ_CONV_TEMP("7E1", "221F12", "tqConv"),
        JLR_MHEV_SOC("7E4", "22F45B", "mhev")
    }

    enum class ExtPollSlot(
        val canHeader: String,
        val command: String,
        val tier: Int
    ) {
        ENGINE_TORQUE("7E0", "221E00", 1),
        GEAR_ENGAGED("7E1", "221E1F", 1),
        TCASE_RANGE("761", "22D125", 1),
        AIR_SPRING_FR("710", "223B03", 1),
        AIR_SPRING_FL("710", "223B04", 1),
        AIR_SPRING_RR("710", "223B05", 1),
        AIR_SPRING_RL("710", "223B06", 1),
        SUSP_HEIGHT("710", "223B3C", 1),
        TERRAIN_MODE("710", "223B4D", 1),
        WHEEL_SPEEDS("7E6", "222808", 1),
        TPMS_FL("751", "222076", 2),
        TPMS_FR("751", "222077", 2),
        TPMS_RR("751", "222078", 2),
        TPMS_RL("751", "222079", 2),
        TIRE_TEMP_FL("751", "222A0A", 2),
        TIRE_TEMP_FR("751", "222A0B", 2),
        TIRE_TEMP_RL("751", "222A0C", 2),
        TIRE_TEMP_RR("751", "222A0D", 2),
        MHEV_PACK_V("7E4", "22490F", 2),
        MHEV_CELL_MAX("7E4", "224903", 2),
        MHEV_CELL_MIN("7E4", "224904", 2),
        MHEV_TEMP_MAX("7E4", "224905", 2),
        MHEV_TEMP_MIN("7E4", "224906", 2)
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

        /* Guard for multi-field / array Chassis & 48V Health cross-thread reads/writes */
        val extLock = Any()

        /* Chassis & 48V MHEV Health state (FL=0, FR=1, RL=2, RR=3) */
        val tirePsi = FloatArray(4)
        val tirePsiValid = BooleanArray(4)
        val tireTempF = FloatArray(4)
        val tireTempValid = BooleanArray(4)
        val airSpringPsi = FloatArray(4)
        val airSpringValid = BooleanArray(4)
        @Volatile var suspHeightRaw: Int = 0
        @Volatile var suspHeightValid: Boolean = false
        @Volatile var terrainModeRaw: Int = 0
        @Volatile var terrainModeValid: Boolean = false
        @Volatile var gearRaw: Int = 0
        @Volatile var gearValid: Boolean = false
        @Volatile var tcaseHighRange: Boolean = true
        @Volatile var tcaseValid: Boolean = false
        @Volatile var engineTorqueLbFt: Float = 0.0f
        @Volatile var engineTorqueValid: Boolean = false
        val wheelSpeedMph = FloatArray(4)
        @Volatile var wheelSpeedValid: Boolean = false
        @Volatile var mhevPackV: Float = 0.0f
        @Volatile var mhevPackVValid: Boolean = false
        @Volatile var mhevCellMaxMv: Int = 0
        @Volatile var mhevCellMinMv: Int = 0
        @Volatile var mhevCellsValid: Boolean = false
        @Volatile var mhevTempMaxF: Float = 0.0f
        @Volatile var mhevTempMinF: Float = 0.0f
        @Volatile var mhevTempValid: Boolean = false

        fun clearExtendedValidity() {
            synchronized(extLock) {
                for (i in 0..3) {
                    tirePsiValid[i] = false
                    tireTempValid[i] = false
                    airSpringValid[i] = false
                }
                suspHeightValid = false
                terrainModeValid = false
                gearValid = false
                tcaseValid = false
                engineTorqueValid = false
                wheelSpeedValid = false
                mhevPackVValid = false
                mhevCellsValid = false
                mhevTempValid = false
            }
        }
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
        ProbeSpec("ECM", "7E0", "015C", "Engine Oil Temp (SAE Mode 01 confirmed)"),
        ProbeSpec("ECM", "7E0", "2203F3", "L663 Sump Oil Temp (alt)"),
        ProbeSpec("ECM", "7E0", "220415", "L663 Engine Oil Pressure (kPa)"),
        ProbeSpec("ECM", "7E0", "221E00", "L663 Calculated Engine Torque (Nm)"),
        ProbeSpec("TCM", "7E1", "221E69", "L663 ZF 8HP Trans Fluid Temp"),
        ProbeSpec("TCM", "7E1", "221F12", "L663 ZF 8HP Torque Converter Temp"),
        ProbeSpec("TCM", "7E1", "221E1F", "L663 ZF 8HP Gear Engaged"),
        ProbeSpec("TCM", "7E1", "221E12", "L663 ZF 8HP Gear Commanded"),
        ProbeSpec("TCM", "7E1", "22201C", "L663 TCM Park/Neutral Status (not T-Case range)"),
        ProbeSpec("TCM", "7E1", "22D9E0", "L663 Engine Torque at TCM (Nm)"),
        ProbeSpec("BECM", "7E4", "22F45B", "L663 48V MHEV Battery SOC %"),
        ProbeSpec("BECM", "7E4", "015B", "SAE Hybrid Battery Pack SOC % (alt)"),
        ProbeSpec("BECM", "7E4", "22490F", "L663 48V Pack Voltage (V)"),
        ProbeSpec("BECM", "7E4", "224903", "L663 48V Max Cell Voltage (mV)"),
        ProbeSpec("BECM", "7E4", "224904", "L663 48V Min Cell Voltage (mV)"),
        ProbeSpec("BECM", "7E4", "224905", "L663 48V Battery Max Temp"),
        ProbeSpec("BECM", "7E4", "224906", "L663 48V Battery Min Temp"),
        ProbeSpec("BECM", "7E4", "224801", "L663 48V BECM Raw / Pack Current"),
        ProbeSpec("TPMS", "751", "222076", "L663 Front-Left Tire Pressure"),
        ProbeSpec("TPMS", "751", "222077", "L663 Front-Right Tire Pressure"),
        ProbeSpec("TPMS", "751", "222078", "L663 Rear-Right Tire Pressure"),
        ProbeSpec("TPMS", "751", "222079", "L663 Rear-Left Tire Pressure"),
        ProbeSpec("TPMS", "751", "22207A", "L663 Spare Tire Pressure"),
        ProbeSpec("TPMS", "751", "222A0A", "L663 Front-Left Tire Temp"),
        ProbeSpec("TPMS", "751", "222A0B", "L663 Front-Right Tire Temp"),
        ProbeSpec("TPMS", "751", "222A0C", "L663 Rear-Left Tire Temp"),
        ProbeSpec("TPMS", "751", "222A0D", "L663 Rear-Right Tire Temp"),
        ProbeSpec("AIRSUS", "710", "223B03", "L663 Front-Right Air Spring Pressure"),
        ProbeSpec("AIRSUS", "710", "223B04", "L663 Front-Left Air Spring Pressure"),
        ProbeSpec("AIRSUS", "710", "223B05", "L663 Rear-Right Air Spring Pressure"),
        ProbeSpec("AIRSUS", "710", "223B06", "L663 Rear-Left Air Spring Pressure"),
        ProbeSpec("AIRSUS", "710", "223B3C", "L663 Air Suspension Height"),
        ProbeSpec("AIRSUS", "710", "223B4D", "L663 Terrain / Driving Mode"),
        ProbeSpec("DCDC", "753", "224837", "L663 DC-DC Converter HV Input Voltage"),
        ProbeSpec("DCDC", "753", "22DD02", "L663 DC-DC 12V Battery Voltage"),
        ProbeSpec("TCCM", "761", "22F188", "TCCM (Center Diff) ECU SW ID"),
        ProbeSpec("TCCM", "761", "22D11C", "L663 TCCM Status DID (OBDb)"),
        ProbeSpec("TCCM", "761", "22D125", "L663 TCCM Range Actuator Pos (+=4-HI / -=4-LO)"),
        ProbeSpec("WHL", "7E6", "222808", "L663 4-Corner Wheel Speeds")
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
                val idx = findSeq(bytes, 0x41, 0x5C)
                if (idx < 0 || idx + 3 > bytes.size) return false
                state.values["oil"] = cToF(bytes[idx + 2].toFloat() - 40.0f)
                state.valid["oil"] = true
                true
            }
            PollSlot.JLR_OIL_PRESSURE -> {
                val idx = findSeq(bytes, 0x62, 0x04, 0x15)
                if (idx < 0 || idx + 5 > bytes.size) return false
                val kpa = (bytes[idx + 3] shl 8) or bytes[idx + 4]
                state.values["oilPress"] = kpa.toFloat() * 0.14503774f
                state.valid["oilPress"] = true
                true
            }
            PollSlot.JLR_TRANS_TEMP -> {
                val idx = findSeq(bytes, 0x62, 0x1E, 0x69)
                if (idx < 0 || idx + 4 > bytes.size) return false
                state.values["trans"] = cToF(bytes[idx + 3].toFloat() - 40.0f)
                state.valid["trans"] = true
                true
            }
            PollSlot.JLR_TQ_CONV_TEMP -> {
                val idx = findSeq(bytes, 0x62, 0x1F, 0x12)
                if (idx < 0 || idx + 4 > bytes.size) return false
                state.values["tqConv"] = cToF((bytes[idx + 3].toFloat() * 2.0f) - 40.0f)
                state.valid["tqConv"] = true
                true
            }
            PollSlot.JLR_MHEV_SOC -> {
                val idx = findSeq(bytes, 0x62, 0xF4, 0x5B)
                if (idx < 0 || idx + 4 > bytes.size) return false
                state.values["mhev"] = (bytes[idx + 3].toFloat() * 100.0f) / 255.0f
                state.valid["mhev"] = true
                true
            }
        }
    }

    private fun findDid(bytes: IntArray, d0: Int, d1: Int, payloadLen: Int): Int {
        val idx = findSeq(bytes, 0x62, d0, d1)
        return if (idx < 0 || idx + 3 + payloadLen > bytes.size) -1 else idx + 3
    }

    fun parseExtPollResponse(state: ParserState, slot: ExtPollSlot, rawResp: String): Boolean {
        val bytes = extractHexBytes(rawResp)
        if (bytes.size < 4) return false

        return synchronized(state.extLock) { when (slot) {
            ExtPollSlot.ENGINE_TORQUE -> {
                val p = findDid(bytes, 0x1E, 0x00, 2)
                if (p < 0) return false
                val signed = ((bytes[p] shl 8) or bytes[p + 1]).toShort().toInt()
                state.engineTorqueLbFt = (signed.toFloat() / 10.0f) * 0.737562f
                state.engineTorqueValid = true
                true
            }
            ExtPollSlot.GEAR_ENGAGED -> {
                val p = findDid(bytes, 0x1E, 0x1F, 1)
                if (p < 0) return false
                state.gearRaw = bytes[p]
                state.gearValid = true
                true
            }
            ExtPollSlot.TCASE_RANGE -> {
                // Confirmed live on L663 TCCM (761 -> 769): signed int16 shift actuator position
                // (+867 [0x0363] in 4-HI, -804 [0xFCDC] in 4-LO). +/-100 deadband prevents mid-shift flicker.
                val p = findDid(bytes, 0xD1, 0x25, 2)
                if (p < 0) return false
                val pos = ((bytes[p] shl 8) or bytes[p + 1]).toShort().toInt()
                if (pos >= 100) {
                    state.tcaseHighRange = true
                    state.tcaseValid = true
                } else if (pos <= -100) {
                    state.tcaseHighRange = false
                    state.tcaseValid = true
                }
                true
            }
            ExtPollSlot.AIR_SPRING_FR,
            ExtPollSlot.AIR_SPRING_FL,
            ExtPollSlot.AIR_SPRING_RR,
            ExtPollSlot.AIR_SPRING_RL -> {
                val didLo = intArrayOf(0x03, 0x04, 0x05, 0x06)
                val corner = intArrayOf(1, 0, 3, 2) // FR, FL, RR, RL -> FL=0,FR=1,RL=2,RR=3
                val k = slot.ordinal - ExtPollSlot.AIR_SPRING_FR.ordinal
                val p = findDid(bytes, 0x3B, didLo[k], 2)
                if (p < 0) return false
                state.airSpringPsi[corner[k]] = bytes[p + 1].toFloat() / 5.0f
                state.airSpringValid[corner[k]] = true
                true
            }
            ExtPollSlot.SUSP_HEIGHT -> {
                val p = findDid(bytes, 0x3B, 0x3C, 1)
                if (p < 0) return false
                state.suspHeightRaw = bytes[p]
                state.suspHeightValid = true
                true
            }
            ExtPollSlot.TERRAIN_MODE -> {
                val p = findDid(bytes, 0x3B, 0x4D, 1)
                if (p < 0) return false
                state.terrainModeRaw = bytes[p]
                state.terrainModeValid = true
                true
            }
            ExtPollSlot.WHEEL_SPEEDS -> {
                val p = findDid(bytes, 0x28, 0x08, 8)
                if (p < 0) return false
                for (c in 0..3) {
                    val raw = (bytes[p + c * 2] shl 8) or bytes[p + c * 2 + 1]
                    state.wheelSpeedMph[c] = raw.toFloat() * (16313.0f / 250000.0f) * 0.621371f
                }
                state.wheelSpeedValid = true
                true
            }
            ExtPollSlot.TPMS_FL,
            ExtPollSlot.TPMS_FR,
            ExtPollSlot.TPMS_RR,
            ExtPollSlot.TPMS_RL -> {
                val didLo = intArrayOf(0x76, 0x77, 0x78, 0x79)
                val corner = intArrayOf(0, 1, 3, 2) // FL, FR, RR, RL -> FL=0,FR=1,RL=2,RR=3
                val k = slot.ordinal - ExtPollSlot.TPMS_FL.ordinal
                val p = findDid(bytes, 0x20, didLo[k], 2)
                if (p < 0) return false
                val raw = (bytes[p] shl 8) or bytes[p + 1]
                state.tirePsi[corner[k]] = raw.toFloat() * 0.01373f * 14.503774f
                state.tirePsiValid[corner[k]] = true
                true
            }
            ExtPollSlot.TIRE_TEMP_FL,
            ExtPollSlot.TIRE_TEMP_FR,
            ExtPollSlot.TIRE_TEMP_RL,
            ExtPollSlot.TIRE_TEMP_RR -> {
                val k = slot.ordinal - ExtPollSlot.TIRE_TEMP_FL.ordinal
                val p = findDid(bytes, 0x2A, 0x0A + k, 1)
                if (p < 0) return false
                state.tireTempF[k] = cToF(bytes[p].toFloat() - 50.0f)
                state.tireTempValid[k] = true
                true
            }
            ExtPollSlot.MHEV_PACK_V -> {
                val p = findDid(bytes, 0x49, 0x0F, 2)
                if (p < 0) return false
                val raw = (bytes[p] shl 8) or bytes[p + 1]
                state.mhevPackV = raw.toFloat() / 100.0f
                state.mhevPackVValid = true
                true
            }
            ExtPollSlot.MHEV_CELL_MAX -> {
                val p = findDid(bytes, 0x49, 0x03, 2)
                if (p < 0) return false
                state.mhevCellMaxMv = (bytes[p] shl 8) or bytes[p + 1]
                state.mhevCellsValid = (state.mhevCellMaxMv > 0 && state.mhevCellMinMv > 0)
                true
            }
            ExtPollSlot.MHEV_CELL_MIN -> {
                val p = findDid(bytes, 0x49, 0x04, 2)
                if (p < 0) return false
                state.mhevCellMinMv = (bytes[p] shl 8) or bytes[p + 1]
                state.mhevCellsValid = (state.mhevCellMaxMv > 0 && state.mhevCellMinMv > 0)
                true
            }
            ExtPollSlot.MHEV_TEMP_MAX -> {
                val p = findDid(bytes, 0x49, 0x05, 1)
                if (p < 0) return false
                val tf = cToF(bytes[p].toFloat() - 40.0f)
                if (!state.mhevTempValid) state.mhevTempMinF = tf
                state.mhevTempMaxF = tf
                state.mhevTempValid = true
                true
            }
            ExtPollSlot.MHEV_TEMP_MIN -> {
                val p = findDid(bytes, 0x49, 0x06, 1)
                if (p < 0) return false
                val tf = cToF(bytes[p].toFloat() - 40.0f)
                if (!state.mhevTempValid) state.mhevTempMaxF = tf
                state.mhevTempMinF = tf
                state.mhevTempValid = true
                true
            }
        } }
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

    /**
     * Read-only Mode 22 discovery list targeting Transfer Case High/Low range on L663:
     * 1) Key TCM (7E1) & ATCM/RLM (710) drivetrain/chassis status DIDs
     * 2) TCCM (761 -> 769) high-probability JLR UDS DID blocks (D1xx, 19xx, 1Exx, 20xx, 3Bxx, DD00..DD1F)
     */
    val TCCM_BASELINE_SPECS: List<ProbeSpec> = listOf(
        ProbeSpec("TCM",    "7E1", "221E1F", "TCM Gear Engaged"),
        ProbeSpec("TCM",    "7E1", "221E12", "TCM Gear Commanded"),
        ProbeSpec("TCM",    "7E1", "221E6A", "TCM Status 1E6A"),
        ProbeSpec("TCM",    "7E1", "221E7C", "TCM Status 1E7C"),
        ProbeSpec("TCM",    "7E1", "22201C", "TCM Park/Neutral Status"),
        ProbeSpec("AIRSUS", "710", "223B3C", "Suspension Ride Height"),
        ProbeSpec("AIRSUS", "710", "223B4D", "Terrain Response Mode"),
        ProbeSpec("AIRSUS", "710", "223B71", "Suspension Height Front"),
        ProbeSpec("AIRSUS", "710", "223B72", "Suspension Height Rear")
    )

    val TCCM_761_SCAN_RANGES: List<Pair<Int, Int>> = listOf(
        0xD100 to 0xD1FF, // Confirmed block on L663 TCCM (D11C HIT)
        0x1900 to 0x19FF, // JLR TCCM driveline block
        0x1E00 to 0x1EFF, // JLR powertrain / diff block
        0x2000 to 0x20FF, // JLR status / TPMS / TCM block
        0x3B00 to 0x3BFF, // JLR chassis / ATCM block
        0xDD00 to 0xDD1F  // JLR standard snapshot block
    )

    fun buildTccmScanList(): List<ProbeSpec> {
        val out = ArrayList<ProbeSpec>(TCCM_BASELINE_SPECS.size + 1312)
        out.addAll(TCCM_BASELINE_SPECS)
        for ((start, end) in TCCM_761_SCAN_RANGES) {
            for (did in start..end) {
                val hex = String.format(Locale.US, "%04X", did)
                out.add(ProbeSpec("TCCM", "761", "22$hex", "TCCM DID $hex"))
            }
        }
        return out
    }

    /**
     * Compares a 4-HI baseline HIT list against a 4-LO re-check HIT list.
     * Returns CHANGED entries first (rawResponse = "BEFORE -> AFTER"), then unchanged HIT entries.
     */
    fun computeTccmDiff(baseline: List<ProbeResult>, latest: List<ProbeResult>): List<ProbeResult> {
        val baseMap = HashMap<String, ProbeResult>(baseline.size)
        for (b in baseline) {
            baseMap["${b.header}:${b.command}"] = b
        }
        val changed = mutableListOf<ProbeResult>()
        val unchanged = mutableListOf<ProbeResult>()
        for (cur in latest) {
            val prev = baseMap["${cur.header}:${cur.command}"]
            val normPrev = prev?.rawResponse?.replace(Regex("\\s+"), " ")?.trim() ?: ""
            val normCur = cur.rawResponse.replace(Regex("\\s+"), " ").trim()
            if (prev != null && normPrev != normCur) {
                changed.add(
                    cur.copy(
                        status = "CHANGED",
                        rawResponse = "$normPrev  ->  $normCur"
                    )
                )
            } else {
                unchanged.add(cur)
            }
        }
        return changed + unchanged
    }
}
