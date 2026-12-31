package com.p4z8n1vr.gh2

import android.content.ActivityNotFoundException
import android.content.Intent
import android.os.Bundle
import android.provider.Settings
import android.widget.Toast
import androidx.activity.ComponentActivity
import androidx.activity.SystemBarStyle
import androidx.activity.compose.BackHandler
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.result.contract.ActivityResultContracts.OpenDocument
import androidx.activity.viewModels
import androidx.compose.animation.Crossfade
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.core.content.edit
import androidx.core.net.toUri
import java.io.File

class MainActivity : ComponentActivity() {
    private val importer by viewModels<DiscImporter>()
    private val drivers by viewModels<DriverManager>()
    private val updates by viewModels<ReleaseUpdates>()
    private val prefs by lazy { getPreferences(MODE_PRIVATE) }

    override fun onResume() {
        super.onResume()
        importer.refresh()
    }

    private fun openExternal(intent: Intent): Boolean = try {
        startActivity(intent)
        true
    } catch (_: ActivityNotFoundException) {
        false
    } catch (_: SecurityException) {
        false
    }

    private fun openLink(url: String): Boolean {
        if (openExternal(Intent(Intent.ACTION_VIEW, url.toUri()))) return true
        Toast.makeText(this, R.string.link_open_error, Toast.LENGTH_LONG).show()
        return false
    }

    private fun openRelease() {
        if (openLink(ProjectLinks.RELEASE)) updates.dismiss()
    }

    private fun requestStorage() {
        val appSettings = Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION, "package:$packageName".toUri())
        if (openExternal(appSettings) || openExternal(Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION))) return
        Toast.makeText(this, R.string.settings_error, Toast.LENGTH_LONG).show()
    }

    private fun loadOptions(): GameOptions {
        val aa = prefs.getString("aa", null)
        val samples = AntiAliasing.legacySamples(aa, prefs.getInt("samples", 4))
        return GameOptions(
            renderer = Renderer.fromPreference(prefs.getString("renderer", null)),
            fps = prefs.getInt("fps", 60),
            height = prefs.getInt("height", if (prefs.getBoolean("hd", true)) 720 else 0),
            antiAliasing = AntiAliasing.fromPreference(aa, samples),
            samples = samples.takeIf { it in AntiAliasing.samples } ?: 4,
            fxaaQuality = prefs.getInt("fxaaQuality", 1).coerceIn(0, 2),
            taaQuality = prefs.getInt("taaQuality", 1).coerceIn(0, 2),
            upscaling = Upscaling.fromPreference(prefs.getString("upscaling", null), prefs.getBoolean("fsr", false)),
            fsr1Quality = prefs.getInt("fsr1Quality", 1).coerceIn(0, 3),
            fsr2Quality = prefs.getInt("fsr2Quality", 0).coerceIn(0, 3),
            anisotropy = prefs.getInt("anisotropy", 1).takeIf { it in GameOptions.anisotropyLevels } ?: 1,
            overlay = prefs.getInt("overlay", 0),
            vsync = prefs.getBoolean("vsync", true),
            wide = prefs.getBoolean("wide", true),
            fastBoot = prefs.getBoolean("fast_boot", false),
        )
    }

    private fun saveOptions(options: GameOptions) = prefs.edit {
        putString("renderer", options.renderer.argument)
        putInt("fps", options.fps)
        putInt("height", options.height)
        putString("aa", options.antiAliasing.name)
        putInt("samples", options.samples)
        putInt("fxaaQuality", options.fxaaQuality)
        putInt("taaQuality", options.taaQuality)
        putString("upscaling", options.upscaling.name)
        putInt("fsr1Quality", options.fsr1Quality)
        putInt("fsr2Quality", options.fsr2Quality)
        putInt("anisotropy", options.anisotropy)
        putInt("overlay", options.overlay)
        putBoolean("vsync", options.vsync)
        putBoolean("wide", options.wide)
        putBoolean("fast_boot", options.fastBoot)
    }

    private fun play(file: File, options: GameOptions) {
        if (drivers.busyMessage != null) return
        if (!file.isFile || !android.os.Environment.isExternalStorageManager()) {
            importer.refresh()
            return
        }
        // Resolve the same Android resource locale as the launcher, including system fallback.
        val args = options.arguments(
            importer.directory, file, applicationInfo.nativeLibraryDir, drivers.active, getString(R.string.game_language),
        )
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
            var settings by rememberSaveable { mutableStateOf(false) }
            BackHandler(enabled = settings) { settings = false }

            LauncherTheme {
                Surface(Modifier.fillMaxSize()) {
                    Crossfade(targetState = settings, label = "Launcher") { showSettings ->
                        if (showSettings) {
                            SettingsScreen(
                                options = options,
                                update = { options = it; saveOptions(it) },
                                drivers = drivers,
                                pick = { driverPicker.launch(arrayOf("*/*")) },
                                checkUpdates = updates::checkNow,
                                openSource = { openLink(ProjectLinks.SOURCE) },
                                back = { settings = false },
                            )
                        } else {
                            LauncherHome(
                                importer = importer,
                                driverBusyMessage = drivers.busyMessage,
                                grant = ::requestStorage,
                                choose = { discPicker.launch(arrayOf("*/*")) },
                                play = { play(it, options) },
                                settings = { settings = true },
                            )
                        }
                    }
                }
                val homeReady = !settings && importer.progress == null && drivers.busyMessage == null
                val result = updates.result
                if (result is UpdateResult.Available && (updates.manual || homeReady)) {
                    UpdateDialog(result.version, ::openRelease, updates::ignore, updates::dismiss)
                } else if (updates.manual) {
                    UpdateStatusDialog(result, updates::dismiss)
                }
            }
        }
    }
}

@Composable
private fun UpdateStatusDialog(result: UpdateResult?, dismiss: () -> Unit) {
    AlertDialog(
        onDismissRequest = dismiss,
        title = { Text(stringResource(R.string.check_updates)) },
        text = {
            if (result == null) LinearProgressIndicator()
            else Text(stringResource(if (result == UpdateResult.Current) R.string.update_current else R.string.update_failed))
        },
        confirmButton = {
            LauncherTextButton(if (result == null) R.string.cancel else android.R.string.ok, dismiss)
        },
    )
}

@Composable
private fun UpdateDialog(version: String, update: () -> Unit, ignore: () -> Unit, cancel: () -> Unit) {
    AlertDialog(
        onDismissRequest = cancel,
        title = { Text(stringResource(R.string.update_title)) },
        text = { Text(stringResource(R.string.update_message, version, BuildConfig.VERSION_NAME)) },
        confirmButton = {
            val press = rememberLauncherPress(CircleShape, filled = true)
            Button(update, modifier = press.modifier, interactionSource = press.source) {
                Text(stringResource(R.string.update_action))
            }
        },
        dismissButton = {
            Row {
                LauncherTextButton(R.string.update_ignore, ignore)
                LauncherTextButton(R.string.cancel, cancel)
            }
        },
    )
}
