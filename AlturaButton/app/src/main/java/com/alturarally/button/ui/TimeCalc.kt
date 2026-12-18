package com.alturarally.button.ui

import java.util.Locale

/**
 * v2.8.0 — the Time Calculator's arithmetic, kept clear of Compose so it can be read and reasoned
 * about on its own.
 *
 * Every value is a signed count of SECONDS. Nothing wraps at 24 hours: 21:40 + 5:00 is 26:40, the
 * same as the reference app, which is why the +24 / -24 keys exist at all.
 *
 * Entry fills from the right and the colons are put in by the formatter, so typing 1 4 3 0 reads
 * 14:30 in h:mm and 0:14:30 in h:mm:ss. The one exception is the right-hand side of x and /, which
 * is a plain count rather than a time.
 *
 * v2.8.1 adds the memory register, the preset nudges, the history entry a sum leaves behind, and
 * the two sign settings. The signs are a display choice only: inside, the operators stay * and /.
 */
enum class TimeMode { HM, HMS }

/** One finished sum, as the history list and the shared text carry it. */
data class CalcHistory(val expr: String, val result: String, val seconds: Long, val hms: Boolean) {
    /** The line the share sheet sends, as the reference app writes it. */
    fun line() = "$expr = $result"
}

data class CalcState(
    val mode: TimeMode = TimeMode.HM,
    /** Digits typed since the last operator or clear. */
    val entry: String = "",
    /** True while `entry` is what the display shows; false when it shows `value`. */
    val typing: Boolean = false,
    /** The settled value on the display. */
    val value: Long = 0L,
    /** Left-hand side of a pending operation. */
    val left: Long? = null,
    /** '+', '-', '*', '/' */
    val op: Char? = null,
    /** The small line under the result. */
    val trail: String = "",
    /** Set when the last action could not be carried out; cleared by the next digit or AC. */
    val fault: Boolean = false,
    /** The memory register. Shown beside the M flag whenever it is not zero. */
    val memory: Long = 0L,
    /** The last change made to memory, for the note the strip shows on its right. */
    val memoryDelta: Long? = null,
    /** What the multiply key draws: the reference app lets this be * or the proper sign. */
    val mulGlyph: String = "*",
    /** What the divide key draws: / or the proper sign. */
    val divGlyph: String = "/"
)

object TimeCalc {

    const val MUL_ASCII = "*"
    const val MUL_PROPER = "×"
    const val DIV_ASCII = "/"
    const val DIV_PROPER = "÷"

    /** The twenty preset slots the reference app ships with: five minutes to a hundred, by fives. */
    val DEFAULT_PRESETS: List<Int> = (1..20).map { it * 5 }

    /** The history list is capped here, as it is in the reference app. */
    const val HISTORY_MAX = 20

    /**
     * v2.9.2: the largest value the calculator will hold, 99999:59:59 either side of zero. A sum
     * that would pass it is refused instead of running on until the arithmetic itself overflows.
     */
    const val LIMIT = 99_999L * 3600 + 59 * 60 + 59

    // ---------------------------------------------------------------- reading and writing

    /** A count is at most four digits; a time is hhhh:mm or hhh:mm:ss. */
    private fun maxDigits(s: CalcState) =
        if (countOperand(s)) 4 else if (s.mode == TimeMode.HM) 6 else 7

    /** True when what is being typed is a plain number rather than a time. */
    private fun countOperand(s: CalcState) = s.op == '*' || s.op == '/'

    /** Minutes and seconds are not capped at 59 on the way in: 0:90 is ninety minutes. */
    fun digitsToSeconds(digits: String, mode: TimeMode): Long {
        val d = digits.ifEmpty { "0" }
        return when (mode) {
            TimeMode.HM -> {
                val m = d.takeLast(2).toLong()
                val h = d.dropLast(2).ifEmpty { "0" }.toLong()
                h * 3600 + m * 60
            }
            TimeMode.HMS -> {
                val sec = d.takeLast(2).toLong()
                val m = d.dropLast(2).takeLast(2).ifEmpty { "0" }.toLong()
                val h = d.dropLast(4).ifEmpty { "0" }.toLong()
                h * 3600 + m * 60 + sec
            }
        }
    }

    /** What the digits typed so far look like on the display, colons and all. */
    fun digitsDisplay(digits: String, mode: TimeMode): String {
        val d = digits.ifEmpty { "0" }
        return when (mode) {
            TimeMode.HM -> {
                val mm = d.takeLast(2).padStart(2, '0')
                val hh = d.dropLast(2).trimStart('0').ifEmpty { "0" }
                "$hh:$mm"
            }
            TimeMode.HMS -> {
                val ss = d.takeLast(2).padStart(2, '0')
                val mm = d.dropLast(2).takeLast(2).padStart(2, '0')
                val hh = d.dropLast(4).trimStart('0').ifEmpty { "0" }
                "$hh:$mm:$ss"
            }
        }
    }

    fun format(total: Long, mode: TimeMode): String {
        val neg = total < 0
        val t = if (neg) -total else total
        val h = t / 3600
        val m = (t % 3600) / 60
        val s = t % 60
        val body = when (mode) {
            TimeMode.HM -> String.format(Locale.US, "%d:%02d", h, m)
            TimeMode.HMS -> String.format(Locale.US, "%d:%02d:%02d", h, m, s)
        }
        return if (neg) "-$body" else body
    }

    /** The operator as the user has asked to see it. */
    fun symbol(op: Char, s: CalcState): String = when (op) {
        '+' -> "+"
        '-' -> "−"
        '*' -> s.mulGlyph
        else -> s.divGlyph
    }

    /** h:mm holds no seconds, so a value shown in that mode is truncated to the minute. */
    private fun fit(v: Long, mode: TimeMode) = if (mode == TimeMode.HM) (v / 60) * 60 else v

    /** Null when the sum cannot be done: a division by zero, or an answer past [LIMIT]. */
    private fun apply(l: Long, op: Char, r: Long): Long? {
        val out = try {
            when (op) {
                '+' -> Math.addExact(l, r)
                '-' -> Math.subtractExact(l, r)
                '*' -> Math.multiplyExact(l, r)
                '/' -> if (r == 0L) return null else l / r
                else -> return null
            }
        } catch (e: ArithmeticException) {
            return null
        }
        return if (out > LIMIT || out < -LIMIT) null else out
    }

    /** Why [apply] refused, in the words the display uses. */
    private fun refusal(op: Char, r: Long) = if (op == '/' && r == 0L) "cannot divide by zero" else "too large"

    private fun pendingTrail(s: CalcState): String {
        val l = s.left
        val o = s.op
        return if (l == null || o == null) "" else format(l, s.mode) + "  " + symbol(o, s)
    }

    private fun entryValue(s: CalcState): Long =
        if (countOperand(s)) s.entry.ifEmpty { "0" }.toLong()
        else digitsToSeconds(s.entry, s.mode)

    /** The right-hand side of a pending operation: what is being typed, or the shown value. */
    private fun rightSide(s: CalcState): Long =
        if (s.typing) entryValue(s) else if (countOperand(s)) 1L else s.value

    private fun rightText(s: CalcState, r: Long): String =
        if (countOperand(s)) r.toString() else format(r, s.mode)

    // ---------------------------------------------------------------- what the screen shows

    fun display(s: CalcState): String = when {
        s.typing && countOperand(s) -> s.entry.ifEmpty { "0" }
        s.typing -> digitsDisplay(s.entry, s.mode)
        else -> format(s.value, s.mode)
    }

    /** The value the memory and preset keys act on: what the display is showing right now. */
    fun shownValue(s: CalcState): Long = if (s.typing) entryValue(s) else s.value

    /**
     * The three parts of the sum that = is about to finish, for the history entry. Null when
     * nothing is pending or the sum cannot be done, so nothing is recorded.
     */
    fun pendingParts(s: CalcState): Triple<String, String, String>? {
        val l = s.left ?: return null
        val o = s.op ?: return null
        val r = rightSide(s)
        if (apply(l, o, r) == null) return null
        return Triple(format(l, s.mode), symbol(o, s), rightText(s, r))
    }

    // ---------------------------------------------------------------- keys

    fun digit(s: CalcState, d: Char): CalcState {
        val cur = if (s.typing) s.entry else ""
        if (cur.length >= maxDigits(s)) return s
        // v2.9.2: a new number begun on top of a finished sum takes that sum's record off the line
        // underneath; left there it described a value the display no longer showed.
        val trail = if (!s.typing && s.op == null) "" else s.trail
        return s.copy(entry = (cur + d).trimStart('0'), typing = true, fault = false, trail = trail)
    }

    /** The 00 key: two digits, or one if only one will fit. */
    fun doubleZero(s: CalcState): CalcState = digit(digit(s, '0'), '0')

    /** Folds a pending operation so the display holds a settled value. */
    private fun settle(s: CalcState): CalcState {
        if (!s.typing) return s
        val r = entryValue(s)
        val l = s.left
        val o = s.op
        if (l == null || o == null) {
            return s.copy(value = fit(r, s.mode), entry = "", typing = false)
        }
        val out = apply(l, o, r)
            ?: return s.copy(entry = "", typing = false, left = null, op = null,
                trail = format(l, s.mode) + " " + symbol(o, s) + " " + rightText(s, r) + "  " + refusal(o, r),
                fault = true)
        // v2.9.2: the pending "a +" comes off the line with the operation it described.
        return s.copy(value = fit(out, s.mode), entry = "", typing = false, left = null, op = null, trail = "")
    }

    fun operator(s: CalcState, op: Char): CalcState {
        // v2.9.2: a fault left by the last sum is cleared here. It used to make this key, +24 / -24
        // and the presets do nothing at all until a digit was typed.
        val t = settle(s.copy(fault = false))
        if (t.fault) return t
        return t.copy(left = t.value, op = op, entry = "", typing = false,
            trail = format(t.value, t.mode) + "  " + symbol(op, t))
    }

    fun evaluate(s: CalcState): CalcState {
        val l = s.left
        val o = s.op
        if (l == null || o == null) return settle(s).copy(trail = "")
        val r = rightSide(s)
        val lhs = format(l, s.mode)
        val rhs = rightText(s, r)
        val out = apply(l, o, r)
            ?: return s.copy(entry = "", typing = false, left = null, op = null,
                trail = "$lhs ${symbol(o, s)} $rhs  ${refusal(o, r)}", fault = true)
        val v = fit(out, s.mode)
        // The whole sum stays on the line underneath, result included, the way the reference app
        // writes it: the small line is a record of what was worked out, not a prompt.
        return s.copy(value = v, entry = "", typing = false, left = null, op = null,
            trail = "$lhs ${symbol(o, s)} $rhs = ${format(v, s.mode)}", fault = false)
    }

    /**
     * C: drops what is being typed. A finished sum's record goes with it; an operation still
     * waiting for its second number stays on the line, because it is still going to happen.
     */
    fun clearEntry(s: CalcState): CalcState =
        s.copy(entry = "", typing = false, value = 0L, trail = pendingTrail(s), fault = false)

    /** AC: back to nothing, keeping the mode, the memory and the sign settings. */
    fun allClear(s: CalcState): CalcState = CalcState(
        mode = s.mode, memory = s.memory, memoryDelta = s.memoryDelta,
        mulGlyph = s.mulGlyph, divGlyph = s.divGlyph
    )

    fun backspace(s: CalcState): CalcState =
        if (s.typing && s.entry.isNotEmpty()) s.copy(entry = s.entry.dropLast(1))
        else s

    /** +24 / -24: a whole day on or off the shown value, for a time that crosses midnight. */
    fun shiftDay(s: CalcState, hours: Int): CalcState = adjust(s, hours * 3600L)

    /**
     * v2.9.2: +24 / -24 and the presets are operations in their own right. They finish whatever
     * sum is being typed and move the answer; pressed straight after an operator, with nothing
     * typed, they take that operator's place. It used to stay armed, so "21:40 +", "+5", "="
     * added the value to itself.
     */
    private fun adjust(s: CalcState, delta: Long): CalcState {
        val t = settle(s.copy(fault = false))
        if (t.fault) return t
        val v = (t.value + delta).coerceIn(-LIMIT, LIMIT)
        return t.copy(value = fit(v, t.mode), entry = "", typing = false, left = null, op = null, trail = "")
    }

    /** The clock key: the time of day as the value on the display. */
    fun setNow(s: CalcState, secondsOfDay: Long): CalcState = place(s, secondsOfDay)

    /**
     * Puts a time on the display from outside the keypad: the clock, or the memory. After + or -
     * it becomes the second number. After x or / it cannot be one - those take a count - so the
     * pending operation is dropped instead of quietly multiplying by one, which is what it did.
     */
    private fun place(s: CalcState, v: Long): CalcState =
        if (countOperand(s))
            s.copy(value = fit(v, s.mode), entry = "", typing = false, fault = false, left = null, op = null, trail = "")
        else
            s.copy(value = fit(v, s.mode), entry = "", typing = false, fault = false,
                trail = if (s.op == null) "" else s.trail)

    fun setMode(s: CalcState, mode: TimeMode): CalcState {
        if (mode == s.mode) return s
        val t = settle(s.copy(fault = false))
        if (t.fault) return t.copy(mode = mode, value = fit(t.value, mode))
        // v2.9.2: a waiting left-hand side changes mode with the display, and its line is rewritten.
        val u = t.copy(mode = mode, value = fit(t.value, mode), entry = "", typing = false,
            left = t.left?.let { fit(it, mode) })
        return if (u.op == null) u else u.copy(trail = pendingTrail(u))
    }

    fun setSigns(s: CalcState, mul: String, div: String): CalcState =
        s.copy(mulGlyph = mul, divGlyph = div)

    // ---------------------------------------------------------------- memory

    fun memoryAdd(s: CalcState): CalcState = intoMemory(s, 1)

    fun memorySubtract(s: CalcState): CalcState = intoMemory(s, -1)

    /**
     * v2.9.2: a count being typed after x or / is not a time, so the sum is finished first and its
     * answer goes to memory. "2:00 x 3 M+" used to add three seconds.
     */
    private fun intoMemory(s: CalcState, sign: Int): CalcState {
        val t = if (s.typing && countOperand(s)) settle(s) else s
        if (t.fault) return t
        // A memory key also ends the number being typed, as it does on any calculator: the next
        // digit starts a new one. It used to carry on, so "1:30 M+ 45" read 130:45.
        val shown = shownValue(t)
        return t.copy(value = shown, entry = "", typing = false,
            memory = (t.memory + shown * sign).coerceIn(-LIMIT, LIMIT), memoryDelta = shown * sign)
    }

    fun memoryClear(s: CalcState): CalcState = s.copy(memory = 0L, memoryDelta = null)

    /** Tapping the M flag brings the register back to the display. */
    fun memoryRecall(s: CalcState): CalcState = place(s, s.memory)

    // ---------------------------------------------------------------- presets

    /**
     * A preset slot, in minutes, added to or taken off the shown value. The panel's + / - toggle
     * decides the sign, so `minutes` arrives already signed.
     */
    fun applyPreset(s: CalcState, minutes: Int): CalcState = adjust(s, minutes * 60L)

    // ---------------------------------------------------------------- history

    /** Puts a finished sum back on the display, in the mode it was worked out in. */
    fun recall(s: CalcState, h: CalcHistory): CalcState {
        val m = if (h.hms) TimeMode.HMS else TimeMode.HM
        return s.copy(mode = m, value = fit(h.seconds, m), entry = "", typing = false,
            left = null, op = null, trail = h.line(), fault = false)
    }
}
