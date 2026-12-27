package com.p4z8n1vr.gh2

import android.content.Context
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.selection.toggleable
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.Saver
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.res.stringArrayResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.res.colorResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.semantics.stateDescription
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.IntSize
import androidx.compose.ui.unit.dp
import androidx.compose.ui.viewinterop.AndroidView
import androidx.core.content.edit
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import kotlin.math.roundToInt

internal val Context.touchPreferences get() = getSharedPreferences("controls", Context.MODE_PRIVATE)

class TouchEditorActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        applyGameOrientation()
        addOnMultiWindowModeChangedListener { applyGameOrientation(it.isInMultiWindowMode) }
        enableEdgeToEdge()
        WindowCompat.getInsetsController(window, window.decorView).apply {
            systemBarsBehavior = WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            hide(WindowInsetsCompat.Type.systemBars())
        }
        val saved = TouchLayout.decode(touchPreferences.getString(GameActivity.TOUCH_LAYOUT, null))
        setContent {
            Gh2Theme {
                Editor(saved, exit = { finish() }, save = { layout ->
                    touchPreferences.edit { putString(GameActivity.TOUCH_LAYOUT, layout.encode()) }
                    finish()
                })
            }
        }
    }
}

private val layoutSaver = Saver<TouchLayout, String>(save = { it.encode() }, restore = { TouchLayout.decode(it) })

@Composable
private fun Editor(saved: TouchLayout, exit: () -> Unit, save: (TouchLayout) -> Unit) {
    var draft by rememberSaveable(stateSaver = layoutSaver) { mutableStateOf(saved) }
    var panel by rememberSaveable { mutableStateOf<Int?>(null) }
    var panelLeft by rememberSaveable { mutableStateOf(false) }
    var testing by rememberSaveable { mutableStateOf(false) }
    var toolbar by rememberSaveable { mutableStateOf(true) }
    var confirm by rememberSaveable { mutableStateOf(false) }
    var dragging by remember { mutableStateOf(false) }
    var area by remember { mutableStateOf(IntSize.Zero) }
    val density = LocalDensity.current.density
    val geometry = remember(draft, area, density) {
        if (area == IntSize.Zero) null else TouchGeometry(draft, area.width.toFloat(), area.height.toFloat(), density)
    }
    fun show(id: Int) {
        // Keep the inspector opposite the selected button while editing.
        panelLeft = id >= 0 && geometry != null && geometry.buttons[id].x > geometry.width / 2
        panel = id
    }
    fun close() {
        when {
            panel != null -> panel = null
            testing -> {
                testing = false
                toolbar = true
            }
            !toolbar -> toolbar = true
            saved != draft -> confirm = true
            else -> exit()
        }
    }
    BackHandler { close() }
    Box(Modifier.fillMaxSize().background(Brush.verticalGradient(listOf(colorResource(R.color.plum), MaterialTheme.colorScheme.background)))) {
        // A quiet fretboard makes brightness and button placement easy to judge.
        Canvas(Modifier.matchParentSize()) {
            val line = Color.White.copy(alpha = 0.08f)
            for (lane in 0..5) {
                val t = (lane - 2.5f) / 5
                drawLine(line, Offset(size.width * (0.5f + t * 0.12f), 0f),
                    Offset(size.width * (0.5f + t * 0.46f), size.height), 1.dp.toPx())
            }
            for (row in 1..10) {
                val t = row * row / 100f
                val w = size.width * (0.06f + t * 0.17f)
                drawLine(line, Offset(center.x - w, t * size.height), Offset(center.x + w, t * size.height))
            }
        }
        if (!testing && toolbar && !dragging && panel == null) {
            Column(Modifier.align(Alignment.Center).fillMaxWidth(0.55f), horizontalAlignment = Alignment.CenterHorizontally) {
                Text(stringResource(R.string.editor_hint), color = Color.White, textAlign = TextAlign.Center,
                    style = MaterialTheme.typography.titleMedium)
                Spacer(Modifier.height(6.dp))
                Text(stringResource(R.string.editor_toolbar_hint), color = MaterialTheme.colorScheme.onSurfaceVariant, textAlign = TextAlign.Center,
                    style = MaterialTheme.typography.bodySmall)
            }
        }
        AndroidView(
            factory = { TouchControls(it, draft, preview = true) },
            modifier = Modifier.matchParentSize(),
            update = { view ->
                view.onAreaChanged = { w, h -> area = IntSize(w, h) }
                view.onChange = { draft = it }
                view.onDragging = {
                    dragging = it
                    if (it) panel = null
                }
                view.onSelect = { id ->
                    when {
                        id >= 0 -> show(id)
                        panel != null -> panel = null
                        else -> toolbar = !toolbar
                    }
                }
                view.configure(draft, !testing, panel ?: -1)
            },
        )
        Box(Modifier.fillMaxSize().windowInsetsPadding(WindowInsets.safeContent).padding(6.dp)) {
            val id = panel
            when {
                dragging -> Unit
                testing && toolbar -> Button(onClick = { close() }, modifier = Modifier.align(Alignment.TopCenter)) {
                    Text(stringResource(R.string.editor_edit))
                }
                id != null -> Inspector(
                    Modifier.align(if (panelLeft) Alignment.CenterStart else Alignment.CenterEnd),
                    id, draft, geometry, change = { draft = it }, select = { show(it) }, done = { panel = null },
                )
                toolbar -> Surface(
                    modifier = Modifier.align(Alignment.TopCenter),
                    shape = MaterialTheme.shapes.extraLarge,
                    color = MaterialTheme.colorScheme.surfaceContainerHigh,
                ) {
                    Row(Modifier.horizontalScroll(rememberScrollState()).padding(horizontal = 8.dp),
                        verticalAlignment = Alignment.CenterVertically) {
                        TextButton(onClick = { close() }) { Text(stringResource(R.string.cancel)) }
                        TextButton(onClick = { show(-1) }) { Text(stringResource(R.string.editor_settings)) }
                        TextButton(onClick = { testing = true }) { Text(stringResource(R.string.editor_test)) }
                        Button(onClick = { save(draft) }) { Text(stringResource(R.string.editor_save)) }
                    }
                }
            }
        }
    }
    if (confirm) {
        AlertDialog(
            onDismissRequest = { confirm = false },
            title = { Text(stringResource(R.string.editor_discard)) },
            confirmButton = { TextButton(onClick = exit) { Text(stringResource(R.string.editor_drop)) } },
            dismissButton = { TextButton(onClick = { confirm = false }) { Text(stringResource(R.string.editor_keep)) } },
        )
    }
}

@Composable
private fun Inspector(
    modifier: Modifier, id: Int, layout: TouchLayout, geometry: TouchGeometry?,
    change: (TouchLayout) -> Unit, select: (Int) -> Unit, done: () -> Unit,
) {
    val names = stringArrayResource(R.array.editor_names)
    Surface(modifier.widthIn(max = 320.dp).fillMaxWidth().fillMaxHeight(),
        shape = MaterialTheme.shapes.large, color = MaterialTheme.colorScheme.surfaceContainerHigh) {
        Column(Modifier.padding(horizontal = 16.dp)) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Text(if (id < 0) stringResource(R.string.editor_all) else names[id],
                    modifier = Modifier.weight(1f), style = MaterialTheme.typography.titleMedium)
                TextButton(onClick = done) { Text(stringResource(R.string.editor_done)) }
            }
            HorizontalDivider()
            key(id) {
                Column(Modifier.verticalScroll(rememberScrollState()).padding(vertical = 12.dp)) {
                    if (id < 0) {
                        Percent(R.string.editor_opacity, layout.opacity) { change(layout.copy(opacity = it)) }
                        Toggle(R.string.editor_labels, layout.labels) { change(layout.copy(labels = it)) }
                        Toggle(R.string.editor_haptics, layout.haptics) { change(layout.copy(haptics = it)) }
                        Toggle(R.string.editor_left, layout.mirrored) { change(layout.copy(mirrored = it)) }
                        Toggle(R.string.editor_snap, layout.snap) { change(layout.copy(snap = it)) }
                        OutlinedButton(onClick = { change(TouchLayout()) }, modifier = Modifier.fillMaxWidth()) {
                            Text(stringResource(R.string.editor_reset_all))
                        }
                        Text(stringResource(R.string.editor_buttons), Modifier.padding(top = 16.dp),
                            style = MaterialTheme.typography.titleSmall)
                        names.forEachIndexed { index, name ->
                            TextButton(onClick = { select(index) }, modifier = Modifier.fillMaxWidth()) {
                                Text(if (layout.keys[index].visible) name else stringResource(R.string.editor_hidden, name))
                            }
                        }
                    } else {
                        val item = layout.keys[id]
                        fun replace(value: Placement) = change(layout.change(id, value))
                        Percent(R.string.editor_size, item.size, 50..175) { replace(item.copy(size = it)) }
                        Percent(R.string.editor_relative_opacity, item.opacity) { replace(item.copy(opacity = it)) }
                        Toggle(R.string.editor_visible, item.visible, !item.visible || layout.keys.count { it.visible } > 1) {
                            replace(item.copy(visible = it))
                        }
                        if (geometry != null) {
                            val b = geometry.buttons[id]
                            Percent(R.string.editor_horizontal, (100 * b.x / geometry.width).roundToInt(), 0..100) {
                                change(geometry.move(id, it * geometry.width / 100f, b.y))
                            }
                            Percent(R.string.editor_vertical, (100 * b.y / geometry.height).roundToInt(), 0..100) {
                                change(geometry.move(id, b.x, it * geometry.height / 100f))
                            }
                        }
                        OutlinedButton(onClick = { replace(Placement()) }, modifier = Modifier.fillMaxWidth()) {
                            Text(stringResource(R.string.editor_reset_key))
                        }
                        TextButton(onClick = { select(-1) }, modifier = Modifier.fillMaxWidth()) {
                            Text(stringResource(R.string.editor_all))
                        }
                    }
                }
            }
        }
    }
}

@Composable
private fun Percent(label: Int, value: Int, range: IntRange = 10..100, change: (Int) -> Unit) {
    val title = stringResource(label)
    Row(verticalAlignment = Alignment.CenterVertically) {
        Text(title, Modifier.weight(1f), style = MaterialTheme.typography.bodyMedium)
        Text("$value%", color = MaterialTheme.colorScheme.primary, style = MaterialTheme.typography.labelLarge)
    }
    val state = remember(range) { SliderState(value.toFloat(), 0, range.first.toFloat()..range.last.toFloat()) }
    SideEffect { state.value = value.toFloat() }
    Slider(state = state, onValueChange = { change(it.roundToInt()) },
        modifier = Modifier.semantics { contentDescription = title; stateDescription = "$value%" })
}

@Composable
private fun Toggle(label: Int, checked: Boolean, enabled: Boolean = true, change: (Boolean) -> Unit) {
    Row(Modifier.fillMaxWidth().heightIn(min = 48.dp)
        .toggleable(checked, enabled = enabled, role = Role.Switch, onValueChange = change),
        verticalAlignment = Alignment.CenterVertically) {
        Text(stringResource(label), Modifier.weight(1f).padding(end = 8.dp), style = MaterialTheme.typography.bodyMedium)
        Switch(checked = checked, onCheckedChange = null, enabled = enabled)
    }
}
