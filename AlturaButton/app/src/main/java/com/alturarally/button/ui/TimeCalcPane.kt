package com.alturarally.button.ui

import android.content.Intent
import androidx.activity.compose.BackHandler
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.RowScope
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.BasicTextField
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.List
import androidx.compose.material.icons.filled.Close
import androidx.compose.material.icons.filled.Edit
import androidx.compose.material.icons.filled.Schedule
import androidx.compose.material.icons.filled.Settings
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Checkbox
import androidx.compose.material3.CheckboxDefaults
import androidx.compose.material3.Icon
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.TextUnit
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import java.time.LocalTime

/**
 * v2.8.0 — the Time Calculator screen; v2.8.1 fills it out to match the reference app.
 *
 * The look is a Datamath: cream housing, dark inset faceplate, red-on-black display, pale keys and
 * an orange equals. The faceplate's nameplate strip, where the real calculator carries the maker's
 * mark, carries the mode switch and the two panel icons instead - the app bar above is Altura's.
 *
 * The display stays dark in both themes, the way the calculator it is drawn from works. The KEYS
 * dim in the dark theme rather than staying cream: a pale slab of keys at night in a car is the one
 * place where being faithful would hurt. The panels follow the theme for the same reason - the
 * reference app's history sheet is white whatever the theme, and that is a flashbang on a night
 * stage.
 */
private class CalcColors(
    val housing: Color,
    val face: Color,
    val glass: Color,
    val lit: Color,
    val litDim: Color,
    val numKey: Color,
    val opKey: Color,
    val keyText: Color,
    val equals: Color,
    val onEquals: Color,
    val chip: Color,
    val chipText: Color,
    val etch: Color,
    val sheet: Color,
    val sheetText: Color,
    val sheetDim: Color,
    val sheetLine: Color
)

private val CalcDark = CalcColors(
    housing = Color(0xFF38352F), face = Color(0xFF191813),
    glass = Color(0xFF0A0906), lit = Color(0xFFFF5A3C), litDim = Color(0xFFE0795A),
    numKey = Color(0xFF4A4740), opKey = Color(0xFF605A4E), keyText = Color(0xFFEDE9DF),
    equals = Color(0xFFC25511), onEquals = Color.White,
    chip = Color(0xFF2A2823), chipText = Color(0xFFCFC9BC), etch = Color(0xFF9A9386),
    sheet = Color(0xFF1E1C17), sheetText = Color(0xFFEDE9DF),
    sheetDim = Color(0xFFA7A092), sheetLine = Color(0xFF3A3832)
)

private val CalcLight = CalcColors(
    housing = Color(0xFFE6E0D2), face = Color(0xFF2A2823),
    glass = Color(0xFF0A0906), lit = Color(0xFFFF5A3C), litDim = Color(0xFFE0795A),
    numKey = Color(0xFFFAF8F2), opKey = Color(0xFFCFC7B4), keyText = Color(0xFF1B1A17),
    equals = Color(0xFFDD6B2A), onEquals = Color(0xFF1B1A17),
    chip = Color(0xFF3A3832), chipText = Color(0xFFD8D3C6), etch = Color(0xFFA79F92),
    sheet = Color(0xFFFFFFFF), sheetText = Color(0xFF1B1A17),
    sheetDim = Color(0xFF6B655A), sheetLine = Color(0xFFDDD8CB)
)

/**
 * v2.9.2: a type size that ignores the phone's font-size setting. The faceplate is a fixed object -
 * keys and a display of set heights - so text that grew with the system setting ran out of its key
 * and out of the display. The history and settings sheets are ordinary text and still scale.
 */
@Composable
private fun fx(size: Float): TextUnit = (size / LocalDensity.current.fontScale).sp

/** Which overlay, if any, is covering the keypad or the screen. */
private enum class CalcPanel { NONE, PRESETS, HISTORY, SETTINGS }

@Composable
fun TimeCalcPane(viewModel: BeaconViewModel, dark: Boolean) {
    val c = if (dark) CalcDark else CalcLight
    val s = viewModel.calc
    var panel by remember { mutableStateOf(CalcPanel.NONE) }

    // v2.9.2: Back closes an open panel. It used to fall through to the app's own handler, which
    // left the calculator for the Button tab with the panel still open behind it.
    BackHandler(enabled = panel != CalcPanel.NONE) { panel = CalcPanel.NONE }

    Box(
        modifier = Modifier.fillMaxSize().background(c.housing)
            .padding(10.dp)
    ) {
        Column(
            modifier = Modifier.fillMaxSize().background(c.face, RoundedCornerShape(12.dp)).padding(10.dp)
        ) {

            // The nameplate strip: mode on the left, the two panels on the right.
            Row(
                // v2.8.2: 48dp so the two panel icons can carry a full-size touch target. The
                // height comes out of the keypad, whose rows were oversized anyway.
                modifier = Modifier.fillMaxWidth().height(48.dp),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.SpaceBetween
            ) {
                Row(
                    modifier = Modifier.background(c.chip, RoundedCornerShape(4.dp)).padding(2.dp),
                    horizontalArrangement = Arrangement.spacedBy(2.dp)
                ) {
                    ModeChip("H:MM", s.mode == TimeMode.HM, c) { viewModel.calcSetMode(TimeMode.HM) }
                    ModeChip("H:MM:SS", s.mode == TimeMode.HMS, c) { viewModel.calcSetMode(TimeMode.HMS) }
                }
                Row(horizontalArrangement = Arrangement.spacedBy(2.dp)) {
                    PanelIcon(Icons.AutoMirrored.Filled.List, "Calculation history", c) {
                        panel = CalcPanel.HISTORY
                    }
                    PanelIcon(Icons.Filled.Settings, "Calculator settings", c) {
                        panel = CalcPanel.SETTINGS
                    }
                }
            }

            // The display. Result large, the sum that produced it small underneath.
            Column(
                modifier = Modifier
                    .fillMaxWidth().height(150.dp).padding(top = 10.dp)
                    .background(c.glass, RoundedCornerShape(5.dp))
                    .padding(14.dp),
                verticalArrangement = Arrangement.Center
            ) {
                // v2.9.2: both lines shrink to fit instead of running off the glass. A monospace
                // digit is about 0.6 of its size wide; 0.62 leaves a little air. On a 360dp phone a
                // nine-character h:mm:ss value was already too wide at full size.
                BoxWithConstraints(modifier = Modifier.fillMaxWidth()) {
                    val shown = TimeCalc.display(s)
                    val big = minOf(56f, maxWidth.value / (shown.length * 0.62f)).coerceAtLeast(18f)
                    Box(modifier = Modifier.fillMaxWidth().height(68.dp), contentAlignment = Alignment.CenterEnd) {
                        Text(
                            shown,
                            fontSize = fx(big), lineHeight = fx(big * 1.2f), fontFamily = FontFamily.Monospace,
                            color = c.lit, textAlign = TextAlign.End, maxLines = 1, softWrap = false
                        )
                    }
                }
                Box(modifier = Modifier.fillMaxWidth().padding(top = 10.dp).height(1.dp).background(Color(0xFF3A2A22)))
                BoxWithConstraints(modifier = Modifier.fillMaxWidth().padding(top = 8.dp)) {
                    val small = minOf(16f, maxWidth.value / (maxOf(1, s.trail.length) * 0.62f)).coerceAtLeast(9f)
                    Box(modifier = Modifier.fillMaxWidth().height(22.dp), contentAlignment = Alignment.CenterEnd) {
                        Text(
                            s.trail,
                            fontSize = fx(small), lineHeight = fx(small * 1.3f), fontFamily = FontFamily.Monospace,
                            color = c.litDim, textAlign = TextAlign.End, maxLines = 1, softWrap = false
                        )
                    }
                }
            }

            // The memory strip: what is in the register, and the last change made to it.
            Row(
                modifier = Modifier.fillMaxWidth().height(26.dp).padding(top = 6.dp),
                verticalAlignment = Alignment.CenterVertically
            ) {
                Row(
                    modifier = Modifier.clickable { viewModel.calcMemoryRecall() },
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    MFlag(c)
                    if (s.memory != 0L) {
                        Text(
                            TimeCalc.format(s.memory, s.mode),
                            modifier = Modifier.padding(start = 8.dp),
                            fontSize = fx(14f), fontFamily = FontFamily.Monospace, color = c.chipText
                        )
                    }
                }
                Spacer(modifier = Modifier.weight(1f))
                s.memoryDelta?.let { d ->
                    val sign = if (d < 0) "−" else "+"
                    Text(
                        "($sign${TimeCalc.format(if (d < 0) -d else d, s.mode)})",
                        fontSize = fx(13f), fontFamily = FontFamily.Monospace, color = c.etch
                    )
                }
            }

            // The function row, in the reference app's order.
            Row(
                modifier = Modifier.fillMaxWidth().height(44.dp).padding(top = 6.dp),
                horizontalArrangement = Arrangement.spacedBy(4.dp)
            ) {
                FnKey(c, { viewModel.calcMemoryClear() }) { MemLabel("C", c) }
                FnKey(c, { viewModel.calcMemorySubtract() }) { MemLabel("−", c) }
                FnKey(c, { viewModel.calcMemoryAdd() }) { MemLabel("+", c) }
                FnKey(c, { viewModel.calcNow(LocalTime.now().toSecondOfDay().toLong()) }) {
                    Icon(Icons.Filled.Schedule, contentDescription = "Use the time now",
                        modifier = Modifier.size(21.dp))
                }
                FnKey(c, { panel = CalcPanel.PRESETS }) {
                    Icon(Icons.Filled.Edit, contentDescription = "Preset minutes",
                        modifier = Modifier.size(20.dp))
                }
            }

            // The keypad, or the preset panel in its place.
            Box(modifier = Modifier.fillMaxWidth().weight(1f).padding(top = 6.dp)) {
                if (panel == CalcPanel.PRESETS) {
                    PresetPanel(viewModel, c) { panel = CalcPanel.NONE }
                } else {
                    Keypad(viewModel, c)
                }
            }
        }

        if (panel == CalcPanel.HISTORY) HistoryPanel(viewModel, c) { panel = CalcPanel.NONE }
        if (panel == CalcPanel.SETTINGS) SettingsPanel(viewModel, c) { panel = CalcPanel.NONE }
    }
}

/** The boxed M the reference app uses on every memory control. */
@Composable
private fun MFlag(c: CalcColors) {
    Box(
        modifier = Modifier.size(19.dp).border(1.dp, c.chipText, RoundedCornerShape(2.dp)),
        contentAlignment = Alignment.Center
    ) { Text("M", fontSize = fx(11f), color = c.chipText, fontWeight = FontWeight.Bold) }
}

/** The boxed M with what the key does to it: C, minus or plus. */
@Composable
private fun MemLabel(suffix: String, c: CalcColors) {
    Row(verticalAlignment = Alignment.CenterVertically) {
        MFlag(c)
        Text(suffix, fontSize = fx(17f), color = c.chipText, modifier = Modifier.padding(start = 3.dp))
    }
}

@Composable
private fun RowScope.FnKey(c: CalcColors, onClick: () -> Unit, content: @Composable () -> Unit) {
    Button(
        onClick = onClick,
        modifier = Modifier.weight(1f).fillMaxHeight(),
        shape = RoundedCornerShape(5.dp),
        contentPadding = PaddingValues(0.dp),
        colors = ButtonDefaults.buttonColors(containerColor = c.chip, contentColor = c.chipText)
    ) { content() }
}

@Composable
private fun PanelIcon(
    icon: androidx.compose.ui.graphics.vector.ImageVector,
    description: String,
    c: CalcColors,
    onClick: () -> Unit
) {
    // v2.8.2: the tap area is the full 48dp Android asks for; the chip inside it is 40dp so the
    // strip does not look like two slabs.
    Box(
        modifier = Modifier.size(48.dp).clickable(onClick = onClick),
        contentAlignment = Alignment.Center
    ) {
        Box(
            modifier = Modifier.size(40.dp).background(c.chip, RoundedCornerShape(5.dp)),
            contentAlignment = Alignment.Center
        ) {
            Icon(icon, contentDescription = description, tint = c.chipText,
                modifier = Modifier.size(22.dp))
        }
    }
}

@Composable
private fun Keypad(viewModel: BeaconViewModel, c: CalcColors) {
    val s = viewModel.calc
    Column(
        modifier = Modifier.fillMaxSize(),
        verticalArrangement = Arrangement.spacedBy(6.dp)
    ) {
        KeyRow {
            OpKey("AC", c, 22) { viewModel.calcAllClear() }
            OpKey("C", c, 22) { viewModel.calcClearEntry() }
            OpKey("⌫", c, 24) { viewModel.calcBackspace() }
            OpKey(s.divGlyph, c, 34) { viewModel.calcOperator('/') }
        }
        KeyRow {
            NumKey("7", c) { viewModel.calcDigit('7') }
            NumKey("8", c) { viewModel.calcDigit('8') }
            NumKey("9", c) { viewModel.calcDigit('9') }
            OpKey(s.mulGlyph, c, 34) { viewModel.calcOperator('*') }
        }
        KeyRow {
            NumKey("4", c) { viewModel.calcDigit('4') }
            NumKey("5", c) { viewModel.calcDigit('5') }
            NumKey("6", c) { viewModel.calcDigit('6') }
            OpKey("−", c, 36) { viewModel.calcOperator('-') }
        }
        KeyRow {
            NumKey("1", c) { viewModel.calcDigit('1') }
            NumKey("2", c) { viewModel.calcDigit('2') }
            NumKey("3", c) { viewModel.calcDigit('3') }
            OpKey("+", c, 36) { viewModel.calcOperator('+') }
        }
        KeyRow {
            NumKey("0", c) { viewModel.calcDigit('0') }
            NumKey("00", c) { viewModel.calcDoubleZero() }
            OpKey("+24", c, 20) { viewModel.calcShiftDay(24) }
            OpKey("−24", c, 20) { viewModel.calcShiftDay(-24) }
        }
        Button(
            onClick = { viewModel.calcEquals() },
            modifier = Modifier.fillMaxWidth().weight(1f),
            shape = RoundedCornerShape(7.dp),
            contentPadding = PaddingValues(0.dp),
            colors = ButtonDefaults.buttonColors(containerColor = c.equals, contentColor = c.onEquals)
        ) { Text("=", fontSize = fx(40f), fontWeight = FontWeight.Bold) }
    }
}

@Composable
private fun ColumnScope.KeyRow(content: @Composable RowScope.() -> Unit) {
    Row(
        modifier = Modifier.fillMaxWidth().weight(1f),
        horizontalArrangement = Arrangement.spacedBy(6.dp),
        content = content
    )
}

@Composable
private fun RowScope.NumKey(label: String, c: CalcColors, onClick: () -> Unit) {
    Button(
        onClick = onClick,
        modifier = Modifier.weight(1f).fillMaxHeight(),
        shape = RoundedCornerShape(7.dp),
        contentPadding = PaddingValues(0.dp),
        colors = ButtonDefaults.buttonColors(containerColor = c.numKey, contentColor = c.keyText)
    ) { Text(label, fontSize = fx(36f), fontWeight = FontWeight.Medium) }
}

@Composable
private fun RowScope.OpKey(label: String, c: CalcColors, size: Int, onClick: () -> Unit) {
    Button(
        onClick = onClick,
        modifier = Modifier.weight(1f).fillMaxHeight(),
        shape = RoundedCornerShape(7.dp),
        contentPadding = PaddingValues(0.dp),
        colors = ButtonDefaults.buttonColors(containerColor = c.opKey, contentColor = c.keyText)
    ) { Text(label, fontSize = fx(size.toFloat()), fontWeight = FontWeight.Medium) }
}

@Composable
private fun ModeChip(label: String, on: Boolean, c: CalcColors, onClick: () -> Unit) {
    Button(
        onClick = onClick,
        shape = RoundedCornerShape(3.dp),
        contentPadding = PaddingValues(horizontal = 12.dp, vertical = 0.dp),
        modifier = Modifier.height(32.dp),
        colors = ButtonDefaults.buttonColors(
            containerColor = if (on) c.equals else Color.Transparent,
            contentColor = if (on) c.onEquals else c.etch
        )
    ) { Text(label, fontSize = fx(12f), letterSpacing = 1.2.sp) }
}

// ---------------------------------------------------------------------- presets

@Composable
private fun PresetPanel(viewModel: BeaconViewModel, c: CalcColors, onClose: () -> Unit) {
    var editing by remember { mutableStateOf(false) }
    var drafts by remember { mutableStateOf(viewModel.calcPresets.map { it.toString() }) }
    val adds = viewModel.calcPresetAdds

    Column(
        modifier = Modifier.fillMaxSize(),
        verticalArrangement = Arrangement.spacedBy(6.dp)
    ) {
        Row(
            modifier = Modifier.fillMaxWidth().height(40.dp),
            horizontalArrangement = Arrangement.spacedBy(6.dp)
        ) {
            ToggleKey("+", adds && !editing, c, Modifier.weight(1f)) {
                if (!editing) viewModel.calcPresetAdds = true
            }
            ToggleKey("−", !adds && !editing, c, Modifier.weight(1f)) {
                if (!editing) viewModel.calcPresetAdds = false
            }
            ToggleKey(if (editing) "OK" else "Edit", editing, c, Modifier.weight(1f)) {
                if (editing) {
                    viewModel.calcSetPresets(
                        drafts.mapIndexed { i, t ->
                            t.trim().toIntOrNull()?.coerceIn(1, 9999) ?: viewModel.calcPresets[i]
                        }
                    )
                    editing = false
                } else {
                    drafts = viewModel.calcPresets.map { it.toString() }
                    editing = true
                }
            }
            Box(
                modifier = Modifier.width(44.dp).fillMaxHeight()
                    .background(c.chip, RoundedCornerShape(5.dp)).clickable(onClick = onClose),
                contentAlignment = Alignment.Center
            ) {
                Icon(Icons.Filled.Close, contentDescription = "Close presets", tint = c.chipText,
                    modifier = Modifier.size(18.dp))
            }
        }

        for (row in 0 until 5) {
            Row(
                modifier = Modifier.fillMaxWidth().weight(1f),
                horizontalArrangement = Arrangement.spacedBy(6.dp)
            ) {
                for (col in 0 until 4) {
                    val i = row * 4 + col
                    if (editing) {
                        Box(
                            modifier = Modifier.weight(1f).fillMaxHeight()
                                .background(c.numKey, RoundedCornerShape(7.dp)).padding(horizontal = 4.dp),
                            contentAlignment = Alignment.Center
                        ) {
                            BasicTextField(
                                value = drafts[i],
                                onValueChange = { v ->
                                    val clean = v.filter { it.isDigit() }.take(4)
                                    drafts = drafts.toMutableList().also { it[i] = clean }
                                },
                                singleLine = true,
                                textStyle = TextStyle(
                                    color = c.keyText, fontSize = fx(22f), textAlign = TextAlign.Center
                                ),
                                cursorBrush = SolidColor(c.equals),
                                keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Number),
                                modifier = Modifier.fillMaxWidth()
                            )
                        }
                    } else {
                        val minutes = viewModel.calcPresets[i]
                        PresetKey(
                            label = (if (adds) "+" else "−") + minutes,
                            c = c,
                            modifier = Modifier.weight(1f)
                        ) { viewModel.calcApplyPreset(minutes) }
                    }
                }
            }
        }
    }
}

@Composable
private fun PresetKey(label: String, c: CalcColors, modifier: Modifier, onClick: () -> Unit) {
    Button(
        onClick = onClick,
        modifier = modifier.fillMaxHeight(),
        shape = RoundedCornerShape(7.dp),
        contentPadding = PaddingValues(0.dp),
        colors = ButtonDefaults.buttonColors(containerColor = c.numKey, contentColor = c.keyText)
    ) { Text(label, fontSize = fx(if (label.length > 4) 22f else 26f), maxLines = 1) }
}

@Composable
private fun ToggleKey(label: String, on: Boolean, c: CalcColors, modifier: Modifier, onClick: () -> Unit) {
    Button(
        onClick = onClick,
        modifier = modifier.fillMaxHeight(),
        shape = RoundedCornerShape(5.dp),
        contentPadding = PaddingValues(0.dp),
        colors = ButtonDefaults.buttonColors(
            containerColor = if (on) c.equals else c.opKey,
            contentColor = if (on) c.onEquals else c.keyText
        )
    ) { Text(label, fontSize = fx(20f)) }
}

// ---------------------------------------------------------------------- history

@Composable
private fun HistoryPanel(viewModel: BeaconViewModel, c: CalcColors, onClose: () -> Unit) {
    val ctx = LocalContext.current
    val rows = viewModel.calcHistory
    var checked by remember { mutableStateOf(setOf<Int>()) }

    // v2.9.3: the empty pointerInput takes every touch that lands on the sheet. Without it a tap on
    // a blank part went through to whatever key or switch of the calculator lay underneath.
    Column(modifier = Modifier.fillMaxSize().background(c.sheet).pointerInput(Unit) {}) {
        Row(
            modifier = Modifier.fillMaxWidth().height(48.dp).padding(horizontal = 12.dp),
            verticalAlignment = Alignment.CenterVertically
        ) {
            Text("Calculation History", fontSize = 17.sp, fontWeight = FontWeight.Medium, color = c.sheetText)
        }
        Row(
            modifier = Modifier.fillMaxWidth().height(44.dp).padding(horizontal = 12.dp),
            verticalAlignment = Alignment.CenterVertically
        ) {
            Text("${checked.size}/${rows.size}", fontSize = 15.sp, color = c.sheetText)
            Spacer(modifier = Modifier.width(16.dp))
            Checkbox(
                checked = rows.isNotEmpty() && checked.size == rows.size,
                onCheckedChange = { on -> checked = if (on) rows.indices.toSet() else emptySet() },
                colors = CheckboxDefaults.colors(checkedColor = c.equals, uncheckedColor = c.sheetDim)
            )
            Text("All Check", fontSize = 15.sp, color = c.sheetText)
            Spacer(modifier = Modifier.weight(1f))
            Box(
                modifier = Modifier.size(32.dp).clickable(onClick = onClose),
                contentAlignment = Alignment.Center
            ) {
                Icon(Icons.Filled.Close, contentDescription = "Close history", tint = c.sheetText,
                    modifier = Modifier.size(22.dp))
            }
        }
        Box(modifier = Modifier.fillMaxWidth().height(1.dp).background(c.sheetLine))

        Column(modifier = Modifier.fillMaxWidth().weight(1f).verticalScroll(rememberScrollState())) {
            if (rows.isEmpty()) {
                Text(
                    "No sums yet.",
                    modifier = Modifier.padding(16.dp),
                    fontSize = 15.sp, color = c.sheetDim
                )
            }
            rows.forEachIndexed { i, h ->
                Row(
                    modifier = Modifier.fillMaxWidth()
                        .clickable { viewModel.calcRecall(h); onClose() }
                        .padding(start = 12.dp, end = 4.dp, top = 8.dp, bottom = 8.dp),
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Column(modifier = Modifier.weight(1f)) {
                        Text(h.expr, fontSize = 15.sp, color = c.sheetDim, fontFamily = FontFamily.Monospace)
                        Text(
                            "= ${h.result}",
                            fontSize = 22.sp, color = c.sheetText, fontFamily = FontFamily.Monospace
                        )
                    }
                    Checkbox(
                        checked = i in checked,
                        onCheckedChange = { on ->
                            checked = if (on) checked + i else checked - i
                        },
                        colors = CheckboxDefaults.colors(checkedColor = c.equals, uncheckedColor = c.sheetDim)
                    )
                }
                Box(modifier = Modifier.fillMaxWidth().height(1.dp).background(c.sheetLine))
            }
        }

        Box(modifier = Modifier.fillMaxWidth().height(1.dp).background(c.sheetLine))
        Row(
            modifier = Modifier.fillMaxWidth().height(52.dp).padding(horizontal = 12.dp),
            verticalAlignment = Alignment.CenterVertically
        ) {
            Text("Checked Item:", fontSize = 15.sp, color = c.sheetText)
            Spacer(modifier = Modifier.weight(1f))
            Button(
                onClick = {
                    val text = rows.filterIndexed { i, _ -> i in checked }
                        .joinToString("\n") { it.line() }
                    if (text.isNotEmpty()) {
                        val send = Intent(Intent.ACTION_SEND).apply {
                            type = "text/plain"
                            putExtra(Intent.EXTRA_TEXT, text)
                        }
                        ctx.startActivity(Intent.createChooser(send, "Sharing text"))
                    }
                },
                enabled = checked.isNotEmpty(),
                shape = RoundedCornerShape(5.dp),
                contentPadding = PaddingValues(horizontal = 14.dp),
                colors = ButtonDefaults.buttonColors(containerColor = c.equals, contentColor = c.onEquals)
            ) { Text("Output", fontSize = 14.sp) }
            Spacer(modifier = Modifier.width(8.dp))
            Button(
                onClick = {
                    viewModel.calcKeepHistory(rows.filterIndexed { i, _ -> i !in checked })
                    checked = emptySet()
                },
                enabled = checked.isNotEmpty(),
                shape = RoundedCornerShape(5.dp),
                contentPadding = PaddingValues(horizontal = 14.dp),
                colors = ButtonDefaults.buttonColors(containerColor = c.equals, contentColor = c.onEquals)
            ) { Text("Delete", fontSize = 14.sp) }
        }
    }
}

// ---------------------------------------------------------------------- settings

@Composable
private fun SettingsPanel(viewModel: BeaconViewModel, c: CalcColors, onClose: () -> Unit) {
    val s = viewModel.calc
    // v2.9.3: as on the history sheet, so a tap on the empty part does not press a key underneath.
    Column(modifier = Modifier.fillMaxSize().background(c.sheet).pointerInput(Unit) {}) {
        Row(
            modifier = Modifier.fillMaxWidth().height(48.dp).padding(horizontal = 12.dp),
            verticalAlignment = Alignment.CenterVertically
        ) {
            Text("Calculator settings", fontSize = 17.sp, fontWeight = FontWeight.Medium, color = c.sheetText)
            Spacer(modifier = Modifier.weight(1f))
            Box(
                modifier = Modifier.size(32.dp).clickable(onClick = onClose),
                contentAlignment = Alignment.Center
            ) {
                Icon(Icons.Filled.Close, contentDescription = "Close settings", tint = c.sheetText,
                    modifier = Modifier.size(22.dp))
            }
        }
        Box(modifier = Modifier.fillMaxWidth().height(1.dp).background(c.sheetLine))

        SignRow(
            "Multiplication sign", s.mulGlyph, TimeCalc.MUL_ASCII, TimeCalc.MUL_PROPER, c
        ) { viewModel.calcSetSigns(it, s.divGlyph) }
        Box(modifier = Modifier.fillMaxWidth().height(1.dp).background(c.sheetLine))
        SignRow(
            "Division sign", s.divGlyph, TimeCalc.DIV_ASCII, TimeCalc.DIV_PROPER, c
        ) { viewModel.calcSetSigns(s.mulGlyph, it) }
        Box(modifier = Modifier.fillMaxWidth().height(1.dp).background(c.sheetLine))

        Text(
            "The sign is what the key and the history show. It changes nothing about the sum.",
            modifier = Modifier.padding(12.dp),
            fontSize = 13.sp, color = c.sheetDim
        )
    }
}

@Composable
private fun SignRow(
    label: String,
    current: String,
    ascii: String,
    proper: String,
    c: CalcColors,
    onPick: (String) -> Unit
) {
    Row(
        modifier = Modifier.fillMaxWidth().height(60.dp).padding(horizontal = 12.dp),
        verticalAlignment = Alignment.CenterVertically
    ) {
        Text(label, fontSize = 15.sp, color = c.sheetText)
        Spacer(modifier = Modifier.weight(1f))
        SignChip(ascii, current == ascii, c) { onPick(ascii) }
        Spacer(modifier = Modifier.width(8.dp))
        SignChip(proper, current == proper, c) { onPick(proper) }
    }
}

@Composable
private fun SignChip(glyph: String, on: Boolean, c: CalcColors, onClick: () -> Unit) {
    Button(
        onClick = onClick,
        modifier = Modifier.size(width = 54.dp, height = 40.dp),
        shape = RoundedCornerShape(5.dp),
        contentPadding = PaddingValues(0.dp),
        colors = ButtonDefaults.buttonColors(
            containerColor = if (on) c.equals else Color.Transparent,
            contentColor = if (on) c.onEquals else c.sheetText
        ),
        border = if (on) null else BorderStroke(1.dp, c.sheetLine)
    ) { Text(glyph, fontSize = 20.sp) }
}
