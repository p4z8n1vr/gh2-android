package com.p4z8n1vr.gh2

import android.graphics.Typeface
import android.text.format.Formatter
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.*
import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.layout.Layout
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.*
import androidx.compose.ui.semantics.heading
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.SpanStyle
import androidx.compose.ui.text.buildAnnotatedString
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.text.withStyle
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import java.io.File

@Composable
internal fun LauncherHome(
    importer: DiscImporter,
    options: GameOptions,
    driverBusyMessage: Int?,
    grant: () -> Unit,
    choose: () -> Unit,
    play: (File) -> Unit,
    graphics: () -> Unit,
) {
    BoxWithConstraints(Modifier.fillMaxSize()) {
        val landscape = maxWidth >= dimensionResource(R.dimen.wide_layout) && maxWidth > maxHeight
        val controls: @Composable () -> Unit = {
            Column(
                Modifier.widthIn(max = dimensionResource(R.dimen.action_width)).fillMaxWidth()
                    .padding(horizontal = dimensionResource(R.dimen.page_padding)),
                horizontalAlignment = Alignment.CenterHorizontally,
            ) {
                DiscActions(importer, driverBusyMessage, grant, choose, play)
                Spacer(Modifier.height(dimensionResource(R.dimen.panel_spacing)))
                GraphicsLink(options, graphics)
            }
        }
        if (landscape) {
            Row(Modifier.fillMaxSize()) {
                Poster(Modifier.weight(1f).fillMaxHeight(), true)
                Box(
                    Modifier.weight(1f).fillMaxHeight().windowInsetsPadding(
                        WindowInsets.safeDrawing.only(WindowInsetsSides.Vertical + WindowInsetsSides.End)
                    ).verticalScroll(rememberScrollState()).padding(vertical = 16.dp),
                    contentAlignment = Alignment.Center,
                ) { controls() }
            }
        } else {
            val minArt = dimensionResource(R.dimen.art_min_height)
            // Measure the actions first. Leave room for the title even when large text
            // or a long error makes the page taller than the window.
            Layout(
                modifier = Modifier.fillMaxWidth().verticalScroll(rememberScrollState()).heightIn(min = maxHeight),
                content = {
                    Poster(Modifier.fillMaxWidth(), false)
                    Column(
                        Modifier.windowInsetsPadding(
                            WindowInsets.safeDrawing.only(WindowInsetsSides.Bottom + WindowInsetsSides.Horizontal)
                        ).padding(top = 8.dp, bottom = dimensionResource(R.dimen.page_padding)),
                    ) { controls() }
                },
            ) { children, limits ->
                val actions = children[1].measure(limits.copy(minWidth = 0, minHeight = 0))
                val height = (limits.minHeight - actions.height).coerceAtLeast(minArt.roundToPx())
                val poster = children[0].measure(limits.copy(minHeight = height, maxHeight = height))
                layout(limits.maxWidth, poster.height + actions.height) {
                    poster.place(0, 0)
                    actions.place((limits.maxWidth - actions.width) / 2, poster.height)
                }
            }
        }
    }
}

@Composable
private fun Poster(modifier: Modifier, landscape: Boolean) {
    val colors = MaterialTheme.colorScheme
    val shade = Brush.verticalGradient(
        0f to colors.surface.copy(alpha = 0.5f),
        0.18f to Color.Transparent,
        0.55f to Color.Transparent,
        0.86f to colors.surface.copy(alpha = 0.85f),
        1f to colors.surface,
    )
    Box(modifier, contentAlignment = Alignment.BottomCenter) {
        Image(painterResource(R.drawable.concert), null, Modifier.matchParentSize(), contentScale = ContentScale.Crop)
        Box(Modifier.matchParentSize().background(shade))
        if (landscape) {
            Box(Modifier.matchParentSize().background(
                Brush.horizontalGradient(0.78f to Color.Transparent, 1f to colors.surface)
            ))
        }
        val title = stringResource(R.string.app_name).uppercase()
        val face = remember { FontFamily(Typeface.create("sans-serif-condensed", Typeface.BOLD_ITALIC)) }
        BoxWithConstraints(
            Modifier.safeDrawingPaddingForTitle(landscape).padding(horizontal = 16.dp),
        ) {
            val size = (maxWidth.value / 6.4f).coerceIn(30f, 68f)
            Text(
                buildAnnotatedString {
                    append(title.substringBeforeLast(' '))
                    withStyle(SpanStyle(color = colors.primary)) { append(" " + title.substringAfterLast(' ')) }
                },
                modifier = Modifier.fillMaxWidth().semantics { heading() },
                fontFamily = face, fontSize = size.sp, lineHeight = size.sp, letterSpacing = (-1.6).sp,
                textAlign = TextAlign.Center,
            )
        }
    }
}

@Composable
private fun Modifier.safeDrawingPaddingForTitle(landscape: Boolean): Modifier {
    val sides = if (landscape) WindowInsetsSides.Start + WindowInsetsSides.Vertical else WindowInsetsSides.Horizontal
    return windowInsetsPadding(WindowInsets.safeDrawing.only(sides)).padding(bottom = if (landscape) 24.dp else 0.dp)
}

@Composable
private fun DiscActions(
    importer: DiscImporter, driverBusyMessage: Int?, grant: () -> Unit, choose: () -> Unit, play: (File) -> Unit,
) {
    val context = LocalContext.current
    val file = importer.image
    val progress = importer.progress
    val error = importer.error
    val colors = MaterialTheme.colorScheme
    if (error != null) {
        Text(stringResource(error), color = colors.error, textAlign = TextAlign.Center)
        Spacer(Modifier.height(16.dp))
    }
    when {
        !importer.access -> {
            Help(stringResource(R.string.access_help))
            MainButton(R.drawable.ic_folder, R.string.grant, grant)
        }
        progress != null -> {
            Help(stringResource(R.string.copying, Formatter.formatShortFileSize(context, progress.bytes)))
            val total = progress.total
            if (total == null) LinearProgressIndicator(Modifier.fillMaxWidth())
            else LinearProgressIndicator(
                progress = { (progress.bytes.toFloat() / total).coerceIn(0f, 1f) },
                modifier = Modifier.fillMaxWidth(),
            )
            LauncherTextButton(R.string.cancel, importer::cancel)
        }
        importer.scanning -> {
            Help(stringResource(R.string.scanning))
            LinearProgressIndicator(Modifier.fillMaxWidth())
        }
        file != null -> {
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                Icon(painterResource(R.drawable.ic_check), null,
                    Modifier.size(16.dp).background(colorResource(R.color.green), CircleShape).padding(2.dp),
                    tint = colors.surface)
                Text(
                    stringResource(R.string.disc_ready, file.name, Formatter.formatShortFileSize(context, file.length())),
                    color = colors.onSurfaceVariant, style = MaterialTheme.typography.bodyMedium,
                    maxLines = 1, overflow = TextOverflow.Ellipsis,
                )
            }
            Spacer(Modifier.height(24.dp))
            driverBusyMessage?.let { Help(stringResource(it)) }
            MainButton(R.drawable.ic_play, R.string.play, { play(file) }, enabled = driverBusyMessage == null)
        }
        else -> {
            if (error == null) Help(stringResource(R.string.import_help, importer.directory.path))
            MainButton(R.drawable.ic_folder, R.string.choose, choose)
            LauncherTextButton(R.string.rescan, importer::refresh)
        }
    }
}

@Composable
private fun Help(text: String) {
    Text(text, color = MaterialTheme.colorScheme.onSurfaceVariant, textAlign = TextAlign.Center,
        style = MaterialTheme.typography.bodyMedium)
    Spacer(Modifier.height(20.dp))
}

@Composable
private fun MainButton(icon: Int, label: Int, action: () -> Unit, enabled: Boolean = true) {
    val press = rememberLauncherPress(CircleShape, filled = true)
    Button(
        action, Modifier.fillMaxWidth().heightIn(min = dimensionResource(R.dimen.primary_height)).then(press.modifier),
        shape = CircleShape, enabled = enabled, interactionSource = press.source,
        contentPadding = PaddingValues(horizontal = 16.dp, vertical = 12.dp),
    ) {
        Icon(painterResource(icon), null, Modifier.size(26.dp))
        Spacer(Modifier.width(8.dp))
        Text(stringResource(label), style = MaterialTheme.typography.titleLarge, fontWeight = FontWeight.Bold,
            textAlign = TextAlign.Center)
    }
}

@Composable
private fun GraphicsLink(options: GameOptions, graphics: () -> Unit) {
    val colors = MaterialTheme.colorScheme
    val renderer = stringArrayResource(R.array.renderer_labels)[options.renderer.ordinal]
    val resolution = stringArrayResource(R.array.height_labels)[resolutions.indexOf(options.height).coerceAtLeast(0)]
    val shape = MaterialTheme.shapes.extraLarge
    val press = rememberLauncherPress(shape)
    Surface(
        graphics, Modifier.fillMaxWidth().then(press.modifier), shape = shape,
        color = colors.surfaceContainer, interactionSource = press.source,
    ) {
        Row(Modifier.padding(horizontal = 20.dp, vertical = 16.dp), verticalAlignment = Alignment.CenterVertically) {
            Icon(painterResource(R.drawable.ic_tune), null, tint = colors.primary)
            Column(Modifier.weight(1f).padding(horizontal = 16.dp)) {
                Text(stringResource(R.string.graphics), style = MaterialTheme.typography.titleMedium)
                Text(stringResource(R.string.graphics_summary, renderer, resolution, options.fps),
                    style = MaterialTheme.typography.bodyMedium, color = colors.onSurfaceVariant)
            }
            Icon(painterResource(R.drawable.ic_next), null, Modifier.size(20.dp), tint = colors.onSurfaceVariant)
        }
    }
}
