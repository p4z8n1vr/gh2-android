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
