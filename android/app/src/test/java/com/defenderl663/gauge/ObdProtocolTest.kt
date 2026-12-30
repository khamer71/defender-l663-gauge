package com.defenderl663.gauge

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class ObdProtocolTest {

    @Test
    fun parsesAllNineMode01AndJlrMode22Pids() {
        val st = ObdProtocol.ParserState()

        // Coolant: 0x88 (136) -> 96 C -> 204.8 F
        assertTrue(ObdProtocol.parsePollResponse(st, ObdProtocol.PollSlot.COOLANT, "41 05 88\r\n>"))
        assertEquals(204.8f, st.values["coolant"]!!, 0.05f)
        assertTrue(st.valid["coolant"] == true)

        // Baro: 0x65 (101 kPa) + MAP: 0x90 (144 kPa) -> Boost = 43 * 0.14503774 = 6.2366 PSI
        assertTrue(ObdProtocol.parsePollResponse(st, ObdProtocol.PollSlot.BARO, "7E8 03 41 33 65"))
        assertTrue(ObdProtocol.parsePollResponse(st, ObdProtocol.PollSlot.MAP, "7E8 03 41 0B 90"))
        assertEquals(6.2366f, st.values["boost"]!!, 0.05f)

        // Intake Air Temp: 0x46 (70) -> 30 C -> 86.0 F
        assertTrue(ObdProtocol.parsePollResponse(st, ObdProtocol.PollSlot.IAT, "410F46"))
        assertEquals(86.0f, st.values["iat"]!!, 0.05f)

        // Engine Load: 0x6B (107) -> 41.96%
        assertTrue(ObdProtocol.parsePollResponse(st, ObdProtocol.PollSlot.ENGINE_LOAD, "41 04 6B"))
        assertEquals(41.96f, st.values["load"]!!, 0.05f)

        // 12V Control Module Voltage: 0x37DC (14300 mV) -> 14.3 V
        assertTrue(ObdProtocol.parsePollResponse(st, ObdProtocol.PollSlot.BATT_12V, "41 42 37 DC"))
        assertEquals(14.3f, st.values["volt"]!!, 0.01f)

        // JLR Oil Temp 2-byte: 0x058E (1422) -> 142.2 - 40 = 102.2 C -> 215.96 F
        assertTrue(ObdProtocol.parsePollResponse(st, ObdProtocol.PollSlot.JLR_OIL_TEMP, "62 03 F4 05 8E"))
        assertEquals(215.96f, st.values["oil"]!!, 0.05f)

        // JLR Oil Temp 1-byte fallback: 0x8C (140) -> 100 C -> 212 F
        assertTrue(ObdProtocol.parsePollResponse(st, ObdProtocol.PollSlot.JLR_OIL_TEMP, "62 03 F4 8C"))
        assertEquals(212.0f, st.values["oil"]!!, 0.05f)

        // JLR/ZF 8HP Trans Temp: 0x81 (129) -> 89 C -> 192.2 F
        assertTrue(ObdProtocol.parsePollResponse(st, ObdProtocol.PollSlot.JLR_TRANS_TEMP, "7E9 04 62 1E 1C 81"))
        assertEquals(192.2f, st.values["trans"]!!, 0.05f)

        // JLR 48V MHEV SOC: 0xC7 (199) -> 78.04%
        assertTrue(ObdProtocol.parsePollResponse(st, ObdProtocol.PollSlot.JLR_MHEV_SOC, "7EC 04 62 49 03 C7"))
        assertEquals(78.04f, st.values["mhev"]!!, 0.05f)
    }

    @Test
    fun rejectsErrorsAndUdsNegativeResponses() {
        val st = ObdProtocol.ParserState()
        assertFalse(ObdProtocol.parsePollResponse(st, ObdProtocol.PollSlot.JLR_OIL_TEMP, "NO DATA"))
        assertFalse(ObdProtocol.parsePollResponse(st, ObdProtocol.PollSlot.JLR_OIL_TEMP, "7F 22 31"))
        assertFalse(ObdProtocol.parsePollResponse(st, ObdProtocol.PollSlot.JLR_OIL_TEMP, "03 7F 22 31"))
        assertFalse(ObdProtocol.parsePollResponse(st, ObdProtocol.PollSlot.COOLANT, "SEARCHING...\r\nUNABLE TO CONNECT"))
    }

    @Test
    fun parsesSingleMultiFrameAndMultiEcuDtcs() {
        // Single frame with count byte (2 DTCs: P0299, U0100)
        val dtcs1 = ObdProtocol.parseDtcResponse("43 02 02 99 C1 00")
        assertNotNull(dtcs1)
        assertEquals(2, dtcs1!!.size)
        assertEquals("P0299", dtcs1[0].code)
        assertEquals("U0100", dtcs1[1].code)

        // Multi-frame ISO-TP
        val dtcs2 = ObdProtocol.parseDtcResponse("00A\r\n0: 43 03 02 99 C1 00\r\n1: 05 62 00 00")
        assertNotNull(dtcs2)
        assertEquals(listOf("P0299", "U0100", "P0562"), dtcs2!!.map { it.code })

        // Clean Mode 03 reply (0 DTCs)
        val dtcsClean = ObdProtocol.parseDtcResponse("43 00")
        assertNotNull(dtcsClean)
        assertTrue(dtcsClean!!.isEmpty())

        // Error reply returns null
        assertNull(ObdProtocol.parseDtcResponse("NO DATA"))
    }

    @Test
    fun classifiesProbeResponsesAccurately() {
        assertEquals("HIT", ObdProtocol.classifyProbeResponse("0105", "7E8 03 41 05 88"))
        assertEquals("HIT", ObdProtocol.classifyProbeResponse("2203F4", "7E8 05 62 03 F4 05 8E"))
        assertEquals("MISS", ObdProtocol.classifyProbeResponse("2203F4", "7E8 03 7F 22 31"))
        assertEquals("MISS", ObdProtocol.classifyProbeResponse("221E1C", "NO DATA"))
        assertEquals("MISS", ObdProtocol.classifyProbeResponse("224903", "TIMEOUT"))
        assertEquals("MISS", ObdProtocol.classifyProbeResponse("2203F4", "7E8 03 62 03 F4")) // missing data byte
        assertEquals(19, ObdProtocol.P400_PROBE_LIST.size)
    }
}
