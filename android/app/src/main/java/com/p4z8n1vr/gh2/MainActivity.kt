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
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.material3.Surface
import androidx.compose.runtime.*
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.ui.Modifier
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
            var graphics by rememberSaveable { mutableStateOf(false) }
            BackHandler(enabled = graphics) { graphics = false }

            LauncherTheme {
                Surface(Modifier.fillMaxSize()) {
                    Crossfade(targetState = graphics, label = "Launcher") { settings ->
                        if (settings) {
                            GraphicsScreen(
                                options = options,
                                update = { options = it; saveOptions(it) },
                                drivers = drivers,
                                pick = { driverPicker.launch(arrayOf("*/*")) },
                                back = { graphics = false },
                            )
                        } else {
                            LauncherHome(
                                importer = importer,
                                options = options,
                                driverBusyMessage = drivers.busyMessage,
                                grant = ::requestStorage,
                                choose = { discPicker.launch(arrayOf("*/*")) },
                                play = { play(it, options) },
                                graphics = { graphics = true },
                            )
                        }
                    }
                }
            }
        }
    }
}
