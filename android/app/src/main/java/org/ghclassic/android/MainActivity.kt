package org.ghclassic.android

import android.content.Intent
import android.os.Bundle
import android.text.format.Formatter
import androidx.activity.ComponentActivity
import androidx.activity.SystemBarStyle
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.result.contract.ActivityResultContracts.OpenDocument
import androidx.activity.viewModels
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.selection.toggleable
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.core.content.edit

internal val amber = Color(0xFFFFB34D)
internal val ink = Color(0xFF111014)

class MainActivity : ComponentActivity() {
    private val importer by viewModels<DiscImporter>()

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val bars = SystemBarStyle.dark(android.graphics.Color.TRANSPARENT)
        enableEdgeToEdge(statusBarStyle = bars, navigationBarStyle = bars)
        setContent {
            val picker = rememberLauncherForActivityResult(OpenDocument()) { uri ->
                if (uri != null) importer.startImport(uri)
            }
            MaterialTheme(darkColorScheme(primary = amber, onPrimary = ink, background = ink)) {
                Surface(modifier = Modifier.fillMaxSize(), color = ink) {
                    Column(
                        Modifier.windowInsetsPadding(WindowInsets.safeDrawing)
                            .verticalScroll(rememberScrollState()).padding(24.dp),
                        horizontalAlignment = Alignment.CenterHorizontally,
                    ) {
                        Column(Modifier.widthIn(max = 520.dp).fillMaxWidth()) {
                            Header()
                            DiscPanel(
                                importer,
                                onChoose = { picker.launch(arrayOf("*/*")) },
                                onPlay = {
                                    val file = importer.image ?: return@DiscPanel
                                    startActivity(Intent(this@MainActivity, GameActivity::class.java).apply {
                                        putExtra(GameActivity.DISC, file.absolutePath)
                                        putExtra(GameActivity.FAST_BOOT, preferences.getBoolean(GameActivity.FAST_BOOT, false))
                                        putExtra(GameActivity.TOUCH, preferences.getBoolean(GameActivity.TOUCH, true))
                                        // The SDL activity runs in a separate process.
                                        putExtra(GameActivity.TOUCH_LAYOUT, touchPreferences.getString(GameActivity.TOUCH_LAYOUT, null))
                                        putExtra(GameActivity.HD, preferences.getBoolean(GameActivity.HD, true))
                                    })
                                },
                            )
                            Spacer(Modifier.height(20.dp))
                            Option(GameActivity.TOUCH, R.string.touch_controls, true)
                            OutlinedButton(
                                onClick = { startActivity(Intent(this@MainActivity, TouchEditorActivity::class.java)) },
                                modifier = Modifier.fillMaxWidth().padding(bottom = 8.dp),
                            ) { Text(stringResource(R.string.edit_controls)) }
                            Option(GameActivity.FAST_BOOT, R.string.fast_boot, false)
                            Option(GameActivity.HD, R.string.hd_resolution, true)
                            HorizontalDivider(Modifier.padding(vertical = 16.dp))
                            Text(
                                stringResource(R.string.controls),
                                color = MaterialTheme.colorScheme.onSurfaceVariant,
                                style = MaterialTheme.typography.bodyMedium,
                            )
                        }
                    }
                }
            }
        }
    }

    private val preferences by lazy { getPreferences(MODE_PRIVATE) }

    @Composable
    private fun Option(key: String, label: Int, default: Boolean) {
        var enabled by remember { mutableStateOf(preferences.getBoolean(key, default)) }
        Row(
            Modifier.fillMaxWidth().toggleable(enabled, role = Role.Switch) {
                enabled = it
                preferences.edit { putBoolean(key, enabled) }
            }.padding(vertical = 10.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            Text(stringResource(label), Modifier.weight(1f).padding(end = 12.dp))
            Switch(checked = enabled, onCheckedChange = null)
        }
    }
}

@Composable
private fun Header() {
    Row(verticalAlignment = Alignment.CenterVertically) {
        Image(painterResource(R.drawable.pick), contentDescription = null, Modifier.size(36.dp))
        Text(
            stringResource(R.string.app_name), Modifier.padding(start = 10.dp),
            style = MaterialTheme.typography.titleLarge, fontWeight = FontWeight.Bold,
        )
    }
    Box(
        Modifier.padding(vertical = 24.dp).fillMaxWidth().clip(RoundedCornerShape(24.dp))
            .background(Brush.horizontalGradient(listOf(Color(0xFF472032), Color(0xFFA74532)))),
    ) {
        // A record sleeve with the grooves clipped to the right edge.
        Canvas(Modifier.matchParentSize()) {
            val center = Offset(size.width, size.height * 0.42f)
            val radius = minOf(size.height, size.width * 0.38f)
            drawCircle(ink, radius, center)
            for (i in 5..12) {
                drawCircle(Color(0xFF423248), radius * i / 13, center, style = Stroke(1.dp.toPx()))
            }
            drawCircle(amber, radius / 3, center)
            drawCircle(ink, radius / 13, center)
        }
        Column(Modifier.padding(24.dp)) {
            Text(stringResource(R.string.disc_region), color = amber, style = MaterialTheme.typography.labelLarge)
            Spacer(Modifier.height(24.dp))
            Text(
                stringResource(R.string.game_title),
                color = Color.White, fontSize = 36.sp, lineHeight = 36.sp,
                fontWeight = FontWeight.Black,
            )
        }
    }
}

@Composable
private fun DiscPanel(importer: DiscImporter, onChoose: () -> Unit, onPlay: () -> Unit) {
    val context = LocalContext.current
    val image = importer.image
    val progress = importer.progress
    if (progress != null) {
        Text(stringResource(R.string.copying, Formatter.formatShortFileSize(context, progress.bytes)))
        Spacer(Modifier.height(12.dp))
        if (progress.total != null) {
            LinearProgressIndicator(
                progress = { (progress.bytes.toFloat() / progress.total).coerceIn(0f, 1f) },
                modifier = Modifier.fillMaxWidth(),
            )
        } else {
            LinearProgressIndicator(Modifier.fillMaxWidth())
        }
        TextButton(onClick = { importer.cancel() }) { Text(stringResource(android.R.string.cancel)) }
        return
    }

    if (image == null) {
        Text(stringResource(R.string.import_help))
    } else {
        Text(stringResource(R.string.ready, image.extension.uppercase(), Formatter.formatShortFileSize(context, image.length())))
    }
    importer.error?.let {
        Text(stringResource(it), Modifier.padding(top = 12.dp), color = MaterialTheme.colorScheme.error)
    }
    Spacer(Modifier.height(20.dp))
    Button(
        onClick = if (image == null) onChoose else onPlay,
        modifier = Modifier.fillMaxWidth().heightIn(min = 56.dp),
    ) {
        Text(stringResource(if (image == null) R.string.choose else R.string.play))
    }
    if (image != null) {
        TextButton(onClick = onChoose, modifier = Modifier.fillMaxWidth()) { Text(stringResource(R.string.replace)) }
    }
}
