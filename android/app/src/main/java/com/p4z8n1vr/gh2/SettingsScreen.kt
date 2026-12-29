package com.p4z8n1vr.gh2

import android.app.LocaleManager
import android.os.LocaleList
import androidx.compose.animation.AnimatedVisibility
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.spring
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.selection.selectable
import androidx.compose.foundation.selection.selectableGroup
import androidx.compose.foundation.selection.toggleable
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.platform.LocalConfiguration
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.res.*
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.unit.LayoutDirection
import androidx.compose.ui.unit.dp
import kotlin.math.roundToInt

private val resolutions = listOf(0, 480, 720, 1080, 1440)

@OptIn(ExperimentalMaterial3Api::class)
@Composable
internal fun SettingsScreen(
    options: GameOptions,
    update: (GameOptions) -> Unit,
    drivers: DriverManager,
    pick: () -> Unit,
    openLink: (String) -> Unit,
    back: () -> Unit,
) {
    val width = Modifier.widthIn(max = dimensionResource(R.dimen.page_width)).fillMaxWidth()
    Column(Modifier.fillMaxSize().safeDrawingPadding(), horizontalAlignment = Alignment.CenterHorizontally) {
        TopAppBar(
            title = { Text(stringResource(R.string.settings), fontWeight = FontWeight.Bold) },
            navigationIcon = {
                val press = rememberLauncherPress(CircleShape)
                IconButton(back, modifier = press.modifier, interactionSource = press.source) {
                    Icon(painterResource(R.drawable.ic_back), stringResource(R.string.back))
                }
            },
            modifier = width,
            windowInsets = WindowInsets(0),
        )
        Column(
            width.verticalScroll(rememberScrollState()).padding(dimensionResource(R.dimen.panel_padding)),
            verticalArrangement = Arrangement.spacedBy(dimensionResource(R.dimen.panel_spacing)),
        ) {
            Group(R.string.renderer) {
                RendererPicker(options.renderer) { update(options.copy(renderer = it)) }
                AnimatedVisibility(options.renderer == Renderer.AUTO) {
                    Note(stringResource(R.string.renderer_help))
                }
            }
            AnimatedVisibility(options.renderer != Renderer.OPENGL) {
                DriverPanel(drivers, pick)
            }
            Group(R.string.display) {
                Choice(R.string.height, R.array.height_labels, resolutions, options.height) { update(options.copy(height = it)) }
                Choice(R.string.fps, R.array.fps_labels, listOf(30, 60, 90, 120), options.fps) { update(options.copy(fps = it)) }
                Choice(R.string.msaa, R.array.msaa_labels, listOf(1, 2, 4, 8), options.samples) { update(options.copy(samples = it)) }
                Choice(R.string.overlay, R.array.overlay_labels, listOf(0, 1, 2, 3), options.overlay) { update(options.copy(overlay = it)) }
            }
            Group(R.string.options) {
                Setting(stringResource(R.string.vsync), options.vsync) { update(options.copy(vsync = it)) }
                Setting(stringResource(R.string.wide), options.wide) { update(options.copy(wide = it)) }
                Setting(stringResource(R.string.fast_boot), options.fastBoot) { update(options.copy(fastBoot = it)) }
                LanguageChoice()
            }
            Group(R.string.about) {
                Row(
                    Modifier.fillMaxWidth().heightIn(min = dimensionResource(R.dimen.setting_height))
                        .padding(horizontal = 8.dp),
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    Text(stringResource(R.string.version), Modifier.weight(1f))
                    Text(BuildConfig.VERSION_NAME, color = MaterialTheme.colorScheme.onSurfaceVariant)
                }
                ProjectLink(R.string.source_code) { openLink(ProjectLinks.SOURCE) }
                ProjectLink(R.string.latest_release) { openLink(ProjectLinks.RELEASE) }
                ProjectLink(R.string.credits) { openLink(ProjectLinks.CREDITS) }
                ProjectLink(R.string.license) { openLink(ProjectLinks.LICENSE) }
            }
        }
    }
}

@Composable
private fun ProjectLink(label: Int, open: () -> Unit) {
    val press = rememberLauncherPress()
    Row(
        Modifier.fillMaxWidth().heightIn(min = dimensionResource(R.dimen.setting_height)).then(press.modifier)
            .clickable(interactionSource = press.source, role = Role.Button, onClick = open)
            .padding(horizontal = 8.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Text(stringResource(label), Modifier.weight(1f))
        Icon(painterResource(R.drawable.ic_external), null, Modifier.size(18.dp),
            tint = MaterialTheme.colorScheme.onSurfaceVariant)
    }
}

@Composable
private fun RendererPicker(current: Renderer, change: (Renderer) -> Unit) {
    val names = stringArrayResource(R.array.renderer_labels)
    val choices = Renderer.entries
    BoxWithConstraints(Modifier.fillMaxWidth().padding(horizontal = 8.dp)) {
        val measurer = rememberTextMeasurer()
        val style = MaterialTheme.typography.labelLarge
        val longest = names.maxOf { measurer.measure(it, style).size.width }
        val minWidthPerButton = with(LocalDensity.current) { longest.toDp() } + 28.dp
        if (maxWidth >= minWidthPerButton * choices.size) {
            RendererTabs(current, names, change)
        } else {
            Column(Modifier.selectableGroup()) {
                choices.forEachIndexed { index, renderer ->
                    RadioOption(names[index], current == renderer) { change(renderer) }
                }
            }
        }
    }
}

@Composable
private fun RendererTabs(current: Renderer, names: Array<String>, change: (Renderer) -> Unit) {
    val colors = MaterialTheme.colorScheme
    val choices = Renderer.entries
    val position by animateFloatAsState(
        current.ordinal.toFloat(), spring(dampingRatio = 0.85f, stiffness = 550f), label = "Renderer selection",
    )
    val highlighted by remember { derivedStateOf { position.roundToInt() } }
    Row(
        Modifier.fillMaxWidth().selectableGroup().background(colors.surfaceContainerHigh, CircleShape)
            .padding(4.dp).drawBehind {
                val width = size.width / choices.size
                val slot = if (layoutDirection == LayoutDirection.Ltr) position else choices.lastIndex - position
                drawRoundRect(
                    colors.primary, topLeft = Offset(slot * width, 0f), size = Size(width, size.height),
                    cornerRadius = CornerRadius(size.height / 2f),
                )
            },
    ) {
        choices.forEachIndexed { index, renderer ->
            val selected = current == renderer
            val press = rememberLauncherPress(CircleShape, filled = selected)
            Box(
                Modifier.weight(1f).heightIn(min = 48.dp).then(press.modifier)
                    .selectable(selected, interactionSource = press.source, role = Role.RadioButton) { change(renderer) },
                contentAlignment = Alignment.Center,
            ) {
                Text(
                    names[index], style = MaterialTheme.typography.labelLarge,
                    color = if (highlighted == index) colors.onPrimary else colors.onSurface,
                )
            }
        }
    }
}

@Composable
private fun RadioOption(label: String, active: Boolean, choose: () -> Unit) {
    val press = rememberLauncherPress()
    Row(
        Modifier.fillMaxWidth().heightIn(min = dimensionResource(R.dimen.setting_height)).then(press.modifier)
            .selectable(active, interactionSource = press.source, role = Role.RadioButton, onClick = choose)
            .padding(horizontal = 8.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        RadioButton(active, onClick = null)
        Text(label, Modifier.padding(start = 16.dp))
    }
}

@Composable
private fun Group(title: Int, content: @Composable ColumnScope.() -> Unit) {
    val colors = MaterialTheme.colorScheme
    Surface(Modifier.fillMaxWidth(), shape = MaterialTheme.shapes.large, color = colors.surfaceContainer) {
        Column(Modifier.padding(start = 8.dp, end = 8.dp, top = 16.dp, bottom = 8.dp)) {
            Text(stringResource(title), Modifier.padding(horizontal = 8.dp),
                style = MaterialTheme.typography.titleSmall, color = colors.primary)
            Spacer(Modifier.height(4.dp))
            content()
        }
    }
}

@Composable
private fun Note(text: String, error: Boolean = false) {
    Text(text, Modifier.padding(8.dp), style = MaterialTheme.typography.bodyMedium,
        color = if (error) MaterialTheme.colorScheme.error else MaterialTheme.colorScheme.onSurfaceVariant)
}

@Composable
private fun LanguageChoice() {
    val manager = checkNotNull(LocalContext.current.getSystemService(LocaleManager::class.java))
    var selected by remember(manager, LocalConfiguration.current) {
        mutableStateOf(manager.applicationLocales[0]?.toLanguageTag()?.substringBefore('-').orEmpty())
    }
    Choice(R.string.language, R.array.language_labels, listOf("", "en", "id"), selected) {
        manager.applicationLocales = LocaleList.forLanguageTags(it)
        // Switching from system to the same explicit language may not recreate the activity.
        selected = it
    }
}

@Composable
private fun <T> Choice(title: Int, labels: Int, values: List<T>, selected: T, change: (T) -> Unit) {
    var expanded by rememberSaveable { mutableStateOf(false) }
    val names = stringArrayResource(labels)
    val label = stringResource(title)
    val press = rememberLauncherPress()
    Row(
        Modifier.fillMaxWidth().heightIn(min = dimensionResource(R.dimen.setting_height)).then(press.modifier)
            .clickable(interactionSource = press.source, role = Role.Button) { expanded = true }
            .padding(horizontal = 8.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Text(label, Modifier.weight(1f).padding(end = 8.dp))
        Text(names[values.indexOf(selected).coerceAtLeast(0)], color = MaterialTheme.colorScheme.onSurfaceVariant)
        Icon(painterResource(R.drawable.ic_next), null, Modifier.padding(start = 8.dp).size(18.dp),
            tint = MaterialTheme.colorScheme.onSurfaceVariant)
    }
    if (expanded) AlertDialog(
        onDismissRequest = { expanded = false },
        title = { Text(label) },
        text = {
            Column(Modifier.verticalScroll(rememberScrollState()).selectableGroup()) {
                values.forEachIndexed { index, value ->
                    RadioOption(names[index], value == selected) { expanded = false; change(value) }
                }
            }
        },
        confirmButton = { LauncherTextButton(R.string.cancel) { expanded = false } },
    )
}

@Composable
private fun Setting(title: String, checked: Boolean, change: (Boolean) -> Unit) {
    val press = rememberLauncherPress()
    Row(
        Modifier.fillMaxWidth().heightIn(min = dimensionResource(R.dimen.setting_height)).then(press.modifier)
            .toggleable(checked, interactionSource = press.source, role = Role.Switch, onValueChange = change)
            .padding(horizontal = 8.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Text(title, Modifier.weight(1f).padding(end = 8.dp))
        Switch(checked, onCheckedChange = null)
    }
}

@Composable
private fun DriverPanel(drivers: DriverManager, pick: () -> Unit) {
    val id = drivers.packageId
    val name = drivers.name
    val busy = drivers.busyMessage
    val colors = MaterialTheme.colorScheme
    val action = id ?: "install"
    var confirmation by rememberSaveable { mutableStateOf<String?>(null) }
    Group(R.string.drivers) {
        drivers.error?.let { Note(stringResource(it), error = true) }
        if (busy != null) {
            Note(stringResource(busy))
            LinearProgressIndicator(Modifier.fillMaxWidth())
        } else {
            when {
                id == null -> Note(stringResource(R.string.system_driver))
                name == null -> Note(stringResource(R.string.driver_invalid), error = true)
                else -> Setting(name, drivers.enabled, drivers::select)
            }
            val press = rememberLauncherPress(CircleShape)
            OutlinedButton(
                { confirmation = action },
                Modifier.fillMaxWidth().padding(horizontal = 8.dp).heightIn(min = 48.dp).then(press.modifier),
                interactionSource = press.source,
            ) {
                if (id == null) {
                    Text(stringResource(R.string.install))
                } else {
                    Icon(painterResource(R.drawable.ic_delete), null, Modifier.size(18.dp), tint = colors.error)
                    Spacer(Modifier.width(8.dp))
                    Text(stringResource(R.string.uninstall), color = colors.error)
                }
            }
        }
    }

    // Bind confirmation to this exact package, even across activity recreation.
    if (confirmation != action || busy != null) return
    AlertDialog(
        onDismissRequest = { confirmation = null },
        title = { Text(stringResource(if (id == null) R.string.driver_alert else R.string.driver_remove_title)) },
        text = {
            if (id == null) Text(stringResource(R.string.driver_warning))
            else Text(stringResource(R.string.driver_remove_message, name ?: stringResource(R.string.custom_driver)))
        },
        confirmButton = {
            val press = rememberLauncherPress(CircleShape, filled = true)
            Button(
                {
                    confirmation = null
                    if (id == null) pick() else drivers.remove(id)
                },
                Modifier.heightIn(min = 48.dp).then(press.modifier),
                colors = if (id == null) ButtonDefaults.buttonColors()
                    else ButtonDefaults.buttonColors(containerColor = colors.error, contentColor = colors.onError),
                interactionSource = press.source,
            ) {
                Text(stringResource(if (id == null) R.string.continue_action else R.string.uninstall))
            }
        },
        dismissButton = { LauncherTextButton(R.string.cancel) { confirmation = null } },
    )
}
