package com.alturarally.button.ble

import java.util.UUID

enum class BeaconFrameMode(val code: Byte, val label: String) {
    BEACON(0x00, "Beacon"),
    IBEACON(0x01, "iBeacon"),
    EDDYSTONE(0x02, "Eddystone")
}

data class BeaconReply(val cmd: Int, val status: Int, val payload: ByteArray) {
    val isOk: Boolean get() = status == 0x00
}

/** Settings the beacon reports in its scan response (service data 0x5242). */
data class BeaconStatus(val batteryPercent: Int?, val intervalStep: Int?, val txStep: Int?)

/** The iBeacon-layout frame the beacon advertises (company 0x004C = iBeacon, otherwise "Beacon"). */
data class BeaconFrame(val mode: BeaconFrameMode, val uuidHex: String, val major: Int, val minor: Int, val measuredPower: Int)

object HolyiotProtocol {
    val NUS_SERVICE_UUID: UUID = UUID.fromString("6e400001-b5a3-f393-e0a9-e50e24dcca9e")
    val NUS_RX_UUID: UUID = UUID.fromString("6e400002-b5a3-f393-e0a9-e50e24dcca9e")
    val NUS_TX_UUID: UUID = UUID.fromString("6e400003-b5a3-f393-e0a9-e50e24dcca9e")
    val CCCD_UUID: UUID = UUID.fromString("00002902-0000-1000-8000-00805f9b34fb")
    val HOLYIOT_SERVICE_DATA_UUID: UUID = UUID.fromString("00005242-0000-1000-8000-00805f9b34fb")
    val EDDYSTONE_SERVICE_UUID: UUID = UUID.fromString("0000feaa-0000-1000-8000-00805f9b34fb")
    const val MAX_PASSWORD_DIGITS = 12
    const val CMD_BUTTON_EVENT = 0x15 // sent by the beacon itself while connected, on every press and release

    const val DEFAULT_PASSWORD_HEX = "AA14061112"
    const val DEFAULT_UUID_HEX = "FDA50693A4E24FB1AFCFC6EB07647825"
    const val DEFAULT_MAJOR = 10011
    const val DEFAULT_MINOR = 19641
    const val DEFAULT_NAME = "Holy-IOT"
    const val DEFAULT_TX_STEP = 6
    const val DEFAULT_INTERVAL_STEP = 1 // 80 ms in the Holyiot app: Altura Button default (factory is 4, 500 ms)
    const val DEFAULT_RSSI_1M = -55

    // Steps 0-5 carry the Holyiot app's own labels (checked on a beacon: its "80 ms" is step 1; measured spacing is
    // about 60 ms). The Holyiot app offers no step 6; about 1000 ms was measured for it.
    val INTERVAL_LABELS = listOf("30 ms", "80 ms", "160 ms", "300 ms", "500 ms", "750 ms", "~1000 ms")
    val TX_LABELS = listOf(
        "Step 0 (caution)", "Step 1 (~ -11 dB)", "Step 2 (~ -4.5 dB)",
        "Step 3 (~ -4 dB)", "Step 4 (~ -1 dB)", "Step 5 (~ -1.5 dB)", "Step 6 (max)"
    )

    fun buildCommand(cmd: Int, data: ByteArray? = null): ByteArray {
        val c = (cmd and 0xFF).toByte()
        if (data == null) return byteArrayOf(0xF3.toByte(), c, 0xF3.toByte())
        return byteArrayOf(0xF3.toByte(), c, 0xF3.toByte(), (data.size and 0xFF).toByte()) + data
    }

    fun packHexDigits(rawHex: String): ByteArray? {
        val clean = rawHex.filter { it.isLetterOrDigit() }.uppercase()
        if (clean.isEmpty() || clean.length % 2 != 0 || !clean.all { it in '0'..'9' || it in 'A'..'F' }) return null
        return ByteArray(clean.length / 2) { i ->
            ((clean[i * 2].digitToInt(16) shl 4) or clean[i * 2 + 1].digitToInt(16)).toByte()
        }
    }

    fun encodeNewPassword(rawHex: String): ByteArray? {
        val p = packHexDigits(rawHex) ?: return null
        if (p.size > 6) return null
        return ByteArray(6) { i -> if (i < p.size) p[i] else 0x00 }
    }

    fun encodeUuid(input: String): ByteArray? {
        val clean = input.replace("-", "").trim().uppercase()
        if (clean.length != 32 || !clean.all { it in '0'..'9' || it in 'A'..'F' }) return null
        return packHexDigits(clean)
    }

    fun encodeUint16BigEndian(value: Int): ByteArray? =
        if (value in 0..65535) byteArrayOf(((value ushr 8) and 0xFF).toByte(), (value and 0xFF).toByte()) else null

    fun encodeDeviceName(name: String): ByteArray {
        val utf8 = name.take(12).toByteArray(Charsets.UTF_8)
        return ByteArray(12) { i -> if (i < utf8.size) utf8[i] else 0x00 }
    }

    fun encodeSignedByte(value: Int): ByteArray? =
        if (value in -128..127) byteArrayOf(value.toByte()) else null

    fun encodeMac(macInput: String): ByteArray? {
        val clean = macInput.replace(":", "").replace("-", "").trim().uppercase()
        return if (clean.length == 12) packHexDigits(clean) else null
    }

    fun parseReply(packet: ByteArray): BeaconReply? {
        if (packet.size < 4 || packet[0] != 0xF3.toByte() || packet[2] != 0xF3.toByte()) return null
        // Data messages carry a length where other answers carry a status: F3 <cmd> F3 <len> <data[len]>.
        // Seen on a beacon: battery answer F3 16 F3 01 5D (93 %), and the button event the beacon sends by itself
        // while connected, F3 15 F3 01 01 (pressed) / F3 15 F3 01 00 (released).
        val c = packet[1].toInt() and 0xFF
        val len = packet[3].toInt() and 0xFF
        if ((c == CMD_BUTTON_EVENT || c == 0x16) && len > 0 && packet.size == 4 + len) {
            return BeaconReply(c, 0x00, packet.copyOfRange(4, packet.size))
        }
        val payload = if (packet.size > 4) packet.copyOfRange(4, packet.size) else ByteArray(0)
        return BeaconReply(packet[1].toInt() and 0xFF, packet[3].toInt() and 0xFF, payload)
    }

    /**
     * Scan-response service data 0x5242. Android strips the 16-bit UUID, so the payload is
     * 41 <battery %> <MAC 6> <interval step> <TX step> 06 00 00. The unstripped form (42 52 41 ...) is tolerated.
     */
    fun parseStatus5242(data: ByteArray?): BeaconStatus? {
        if (data == null || data.isEmpty()) return null
        val off = when {
            data.size >= 4 && data[0] == 0x42.toByte() && data[1] == 0x52.toByte() && data[2] == 0x41.toByte() -> 3
            data[0] == 0x41.toByte() && data.size >= 2 -> 1
            else -> 0
        }
        val batt = (data[off].toInt() and 0xFF).takeIf { it in 0..100 }
        val interval = data.getOrNull(off + 7)?.let { it.toInt() and 0xFF }?.takeIf { it in 0..6 }
        val tx = data.getOrNull(off + 8)?.let { it.toInt() and 0xFF }?.takeIf { it in 0..6 }
        return BeaconStatus(batt, interval, tx)
    }

    fun parseBatteryFromServiceData5242(data: ByteArray?): Int? = parseStatus5242(data)?.batteryPercent

    /**
     * Button state in the 0x5242 service data, read the way the Altura rally computer firmware reads it:
     * a measurement-type byte 06 (button) followed by its value, 01 while pressed. The pair sits at bytes
     * 10/11 of the 13-byte payload (8/9 of the 10-byte payload of other firmware).
     * Returns null when the payload carries no button field.
     */
    fun parseButtonPressed(data: ByteArray?): Boolean? {
        if (data == null) return null
        val i = if (data.size >= 12) 10 else 8
        if (i + 1 < data.size && data[i] == 0x06.toByte()) return data[i + 1] == 0x01.toByte()
        return null
    }

    /** Manufacturer data of the advert: 02 15 <UUID 16> <major 2> <minor 2> <measured power 1>. */
    fun parseBeaconFrame(companyId: Int, data: ByteArray?): BeaconFrame? {
        if (data == null || data.size < 23 || data[0] != 0x02.toByte() || data[1] != 0x15.toByte()) return null
        val uuid = data.copyOfRange(2, 18).joinToString("") { "%02X".format(it.toInt() and 0xFF) }
        val major = ((data[18].toInt() and 0xFF) shl 8) or (data[19].toInt() and 0xFF)
        val minor = ((data[20].toInt() and 0xFF) shl 8) or (data[21].toInt() and 0xFF)
        val mode = if (companyId == 0x004C) BeaconFrameMode.IBEACON else BeaconFrameMode.BEACON
        return BeaconFrame(mode, uuid, major, minor, data[22].toInt())
    }

    private fun isHex(s: String) = s.all { it in '0'..'9' || it in 'A'..'F' }

    fun cleanPassword(raw: String): String = raw.trim().uppercase()

    /** Password as the beacon stores it: 6 bytes, padded with 00 (what the Holyiot app displays). */
    fun storedPasswordForm(raw: String): String = cleanPassword(raw).padEnd(MAX_PASSWORD_DIGITS, '0')

    /** Null when [raw] can be sent as a login password, otherwise the reason it cannot. */
    fun loginPasswordError(raw: String): String? {
        val p = cleanPassword(raw)
        return when {
            p.isEmpty() -> "Enter the beacon password"
            !isHex(p) -> "Only 0-9 and A-F are allowed"
            p.length % 2 != 0 -> "Needs an even number of digits"
            p.length > MAX_PASSWORD_DIGITS -> "At most $MAX_PASSWORD_DIGITS digits"
            else -> null
        }
    }

    /**
     * Stricter rules for a NEW password, so it can always be typed again in this app and the Holyiot app:
     * hex digits, even count, 2-12 digits, and no 00 pair (indistinguishable from the beacon's padding).
     */
    fun newPasswordError(raw: String): String? {
        loginPasswordError(raw)?.let { return it }
        val p = cleanPassword(raw)
        if (p.chunked(2).any { it == "00" }) return "Must not contain a 00 pair (the beacon pads with 00)"
        return null
    }

    fun passwordHasLetters(raw: String): Boolean = cleanPassword(raw).any { it in 'A'..'F' }

    fun parseBatteryFromCommand16(reply: BeaconReply): Int? {
        if (reply.cmd != 0x16 || !reply.isOk || reply.payload.isEmpty()) return null
        val raw = reply.payload[0].toInt() and 0xFF
        return if (raw in 0..100) raw else null
    }
}
