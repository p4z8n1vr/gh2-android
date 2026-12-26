package com.p4z8n1vr.gh2

import android.content.ActivityNotFoundException
import android.content.Intent
import android.os.Bundle
import android.provider.Settings
import android.text.format.Formatter
import android.widget.Toast
import androidx.activity.ComponentActivity
import androidx.activity.SystemBarStyle
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.result.contract.ActivityResultContracts.OpenDocument
import androidx.activity.viewModels
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.selection.toggleable
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.*
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.core.content.edit
import androidx.core.net.toUri
import java.io.File

class MainActivity : ComponentActivity() {
    private val importer by viewModels<DiscImporter>()
    private val drivers by viewModels<DriverManager>()
    private val prefs by lazy { getPreferences(MODE_PRIVATE) }

    override fun onResume() {
        super.onResume()
        importer.refresh()
    }

    private fun requestStorage() {
        val appSettings = Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION, "package:$packageName".toUri())
        for (intent in listOf(appSettings, Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION))) {
            try {
                startActivity(intent)
                return
            } catch (_: ActivityNotFoundException) {
                continue
            } catch (_: SecurityException) {
                continue
            }
        }
        Toast.makeText(this, R.string.settings_error, Toast.LENGTH_LONG).show()
    }

    private fun loadOptions() = GameOptions(
        renderer = Renderer.fromPreference(prefs.getString("renderer", null)),
        fps = prefs.getInt("fps", 60),
        height = prefs.getInt("height", if (prefs.getBoolean("hd", true)) 720 else 0),
        samples = prefs.getInt("samples", 4),
        overlay = prefs.getInt("overlay", 0),
        vsync = prefs.getBoolean("vsync", true),
        wide = prefs.getBoolean("wide", true),
        fastBoot = prefs.getBoolean("fast_boot", false),
    )

    private fun saveOptions(options: GameOptions) = prefs.edit {
        putString("renderer", options.renderer.argument)
        putInt("fps", options.fps)
        putInt("height", options.height)
        putInt("samples", options.samples)
        putInt("overlay", options.overlay)
        putBoolean("vsync", options.vsync)
        putBoolean("wide", options.wide)
        putBoolean("fast_boot", options.fastBoot)
    }

    private fun play(file: File, options: GameOptions) {
        if (!file.isFile || !android.os.Environment.isExternalStorageManager()) {
            importer.refresh()
            return
        }
        val args = options.arguments(importer.directory, file, applicationInfo.nativeLibraryDir, drivers.active)
        startActivity(Intent(this, GameActivity::class.java)
            .putExtra(GameActivity.ARGUMENTS, args).putExtra(GameActivity.FPS, options.fps))
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val bars = SystemBarStyle.dark(android.graphics.Color.TRANSPARENT)
        enableEdgeToEdge(statusBarStyle = bars, navigationBarStyle = bars)
        setContent {
            val discPicker = rememberLauncherForActivityResult(OpenDocument()) { it?.let(importer::startImport) }
            val driverPicker = rememberLauncherForActivityResult(OpenDocument()) { it?.let(drivers::install) }
            var options by remember { mutableStateOf(loadOptions()) }
            Gh2Theme {
                val library: @Composable () -> Unit = {
                    Header()
                    DiscPanel(importer, drivers.installing, ::requestStorage,
                        { discPicker.launch(arrayOf("*/*")) }, { play(it, options) })
                    Panel(R.string.controls_title) { Note(stringResource(R.string.controls)) }
                }
                val graphics: @Composable () -> Unit = {
                    GraphicsPanel(options) { options = it; saveOptions(it) }
                    if (options.renderer != Renderer.OPENGL)
                        DriverPanel(drivers) { driverPicker.launch(arrayOf("*/*")) }
                }
                Surface(Modifier.fillMaxSize()) {
                    BoxWithConstraints(Modifier.safeDrawingPadding(), contentAlignment = Alignment.TopCenter) {
                        val gap = Arrangement.spacedBy(dimensionResource(R.dimen.panel_spacing))
                        val page = Modifier.widthIn(max = dimensionResource(R.dimen.page_width))
                            .fillMaxWidth().verticalScroll(rememberScrollState()).padding(dimensionResource(R.dimen.page_padding))
                        if (maxWidth >= dimensionResource(R.dimen.wide_layout)) {
                            Row(page, horizontalArrangement = gap) {
                                Column(Modifier.weight(1f), verticalArrangement = gap) { library() }
                                Column(Modifier.weight(1f), verticalArrangement = gap) { graphics() }
                            }
                        } else {
                            Column(page, verticalArrangement = gap) { library(); graphics() }
                        }
                    }
                }
            }
        }
    }
}

@Composable
private fun Header() {
    val colors = MaterialTheme.colorScheme
    Column(
        Modifier.fillMaxWidth()
            .background(Brush.linearGradient(listOf(colorResource(R.color.plum), colors.surfaceContainer)),
                MaterialTheme.shapes.extraLarge)
            .padding(24.dp),
        verticalArrangement = Arrangement.spacedBy(8.dp),
    ) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Image(painterResource(R.drawable.pick), null, Modifier.size(38.dp))
            Spacer(Modifier.weight(1f))
            Text(stringResource(R.string.game_id), style = MaterialTheme.typography.labelMedium, color = colors.primary)
        }
        Spacer(Modifier.height(8.dp))
        Text(stringResource(R.string.app_name), style = MaterialTheme.typography.headlineLarge, fontWeight = FontWeight.Black)
        Text(stringResource(R.string.disc_region), style = MaterialTheme.typography.labelMedium,
            color = colors.onSurfaceVariant)
    }
}

@Composable
private fun Panel(title: Int, content: @Composable ColumnScope.() -> Unit) {
    Surface(Modifier.fillMaxWidth(), shape = MaterialTheme.shapes.extraLarge, color = MaterialTheme.colorScheme.surfaceContainer) {
        Column(Modifier.padding(dimensionResource(R.dimen.panel_padding)), verticalArrangement = Arrangement.spacedBy(10.dp)) {
            Text(stringResource(title), style = MaterialTheme.typography.titleLarge, fontWeight = FontWeight.Bold)
            content()
        }
    }
}

@Composable
private fun Note(text: String, error: Boolean = false) {
    Text(text, style = MaterialTheme.typography.bodyMedium,
        color = if (error) MaterialTheme.colorScheme.error else MaterialTheme.colorScheme.onSurfaceVariant)
}

@Composable
private fun DiscPanel(importer: DiscImporter, blocked: Boolean, grant: () -> Unit, choose: () -> Unit, play: (File) -> Unit) {
    val context = LocalContext.current
    val file = importer.image
    val progress = importer.progress
    Panel(R.string.game_files) {
        Text(importer.directory.path, style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.primary)
        importer.error?.let { Note(stringResource(it), error = true) }
        when {
            !importer.access -> {
                Note(stringResource(R.string.access_help))
                Button(grant, Modifier.fillMaxWidth()) { Text(stringResource(R.string.grant)) }
            }
            progress != null -> {
                Note(stringResource(R.string.copying, Formatter.formatShortFileSize(context, progress.bytes)))
                val total = progress.total
                if (total == null) LinearProgressIndicator(Modifier.fillMaxWidth())
                else LinearProgressIndicator(progress = { progress.bytes.toFloat() / total }, modifier = Modifier.fillMaxWidth())
                TextButton(importer::cancel) { Text(stringResource(R.string.cancel)) }
            }
            importer.scanning -> {
                Note(stringResource(R.string.scanning))
                LinearProgressIndicator(Modifier.fillMaxWidth())
            }
            file != null -> {
                Note(stringResource(R.string.ready, file.name, Formatter.formatShortFileSize(context, file.length())))
                Button({ play(file) }, Modifier.fillMaxWidth().heightIn(min = 56.dp), enabled = !blocked) {
                    Text(stringResource(R.string.play), style = MaterialTheme.typography.titleMedium)
                }
            }
            else -> {
                Note(stringResource(R.string.import_help))
                FlowRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    Button(choose) { Text(stringResource(R.string.choose)) }
                    OutlinedButton(importer::refresh) { Text(stringResource(R.string.rescan)) }
                }
            }
        }
    }
}

@Composable
private fun GraphicsPanel(options: GameOptions, update: (GameOptions) -> Unit) {
    Panel(R.string.graphics) {
        Choice(R.string.renderer, R.array.renderer_labels, Renderer.entries, options.renderer) {
            update(options.copy(renderer = it))
        }
        Note(stringResource(R.string.renderer_help))
        Choice(R.string.fps, R.array.fps_labels, listOf(30, 60, 90, 120), options.fps) { update(options.copy(fps = it)) }
        Note(stringResource(R.string.display_help))
        Choice(R.string.height, R.array.height_labels, listOf(0, 480, 720, 1080, 1440), options.height) {
            update(options.copy(height = it))
        }
        Choice(R.string.msaa, R.array.msaa_labels, listOf(1, 2, 4, 8), options.samples) { update(options.copy(samples = it)) }
        Choice(R.string.overlay, R.array.overlay_labels, listOf(0, 1, 2, 3), options.overlay) { update(options.copy(overlay = it)) }
        HorizontalDivider()
        Setting(stringResource(R.string.vsync), options.vsync) { update(options.copy(vsync = it)) }
        Setting(stringResource(R.string.wide), options.wide) { update(options.copy(wide = it)) }
        Setting(stringResource(R.string.fast_boot), options.fastBoot) { update(options.copy(fastBoot = it)) }
    }
}

@Composable
private fun <T> Choice(title: Int, labels: Int, values: List<T>, selected: T, change: (T) -> Unit) {
    val names = stringArrayResource(labels)
    Column {
        Text(stringResource(title), style = MaterialTheme.typography.titleSmall)
        FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
            values.forEachIndexed { i, value ->
                FilterChip(value == selected, { change(value) }, { Text(names[i]) })
            }
        }
    }
}

@Composable
private fun Setting(title: String, checked: Boolean, change: (Boolean) -> Unit) {
    Row(Modifier.fillMaxWidth().toggleable(checked, role = Role.Switch, onValueChange = change),
        verticalAlignment = Alignment.CenterVertically) {
        Text(title, Modifier.weight(1f))
        Switch(checked, onCheckedChange = null)
    }
}

@Composable
private fun DriverPanel(drivers: DriverManager, pick: () -> Unit) {
    var confirm by remember { mutableStateOf(false) }
    Panel(R.string.drivers) {
        Text(drivers.active?.let { drivers.name } ?: stringResource(R.string.system_driver),
            color = MaterialTheme.colorScheme.primary)
        Note(stringResource(R.string.driver_note))
        if (drivers.failed) Note(stringResource(R.string.driver_error), error = true)
        if (drivers.installing) {
            Note(stringResource(R.string.driver_busy))
            LinearProgressIndicator(Modifier.fillMaxWidth())
        } else {
            drivers.name?.let { Setting(stringResource(R.string.driver_enable, it), drivers.enabled, drivers::select) }
            OutlinedButton({ confirm = true }, Modifier.fillMaxWidth()) { Text(stringResource(R.string.install)) }
        }
    }
    if (confirm) AlertDialog(
        onDismissRequest = { confirm = false },
        title = { Text(stringResource(R.string.driver_alert)) },
        text = { Text(stringResource(R.string.driver_warning)) },
        confirmButton = { Button({ confirm = false; pick() }) { Text(stringResource(R.string.continue_action)) } },
        dismissButton = { TextButton({ confirm = false }) { Text(stringResource(R.string.cancel)) } },
    )
}
