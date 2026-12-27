package com.p4z8n1vr.gh2

import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.res.colorResource

@Composable
internal fun Gh2Theme(content: @Composable () -> Unit) {
    val ink = colorResource(R.color.ink)
    MaterialTheme(
        colorScheme = darkColorScheme(
            background = ink, surface = ink,
            primary = colorResource(R.color.amber), onPrimary = ink,
            secondaryContainer = colorResource(R.color.accent),
            onSecondaryContainer = colorResource(R.color.amber),
            surfaceContainer = colorResource(R.color.surface),
            surfaceContainerHigh = colorResource(R.color.raised),
            onSurfaceVariant = colorResource(R.color.muted),
        ),
        content = content,
    )
}

@Composable
internal fun LauncherTheme(content: @Composable () -> Unit) {
    val stage = colorResource(R.color.stage)
    val title = colorResource(R.color.porcelain)
    val gold = colorResource(R.color.spotlight)
    val raised = colorResource(R.color.stage_raised)
    val stroke = colorResource(R.color.stage_outline)
    MaterialTheme(
        colorScheme = darkColorScheme(
            background = stage, surface = stage,
            onSurface = title, onBackground = title,
            primary = gold, onPrimary = stage,
            secondaryContainer = gold, onSecondaryContainer = stage,
            surfaceContainer = colorResource(R.color.stage_panel),
            surfaceContainerHigh = raised, surfaceVariant = raised,
            onSurfaceVariant = colorResource(R.color.stage_muted),
            outline = stroke, outlineVariant = stroke,
        ),
        content = content,
    )
}
