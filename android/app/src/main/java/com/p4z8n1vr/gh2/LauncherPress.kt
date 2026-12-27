package com.p4z8n1vr.gh2

import androidx.compose.animation.core.Animatable
import androidx.compose.animation.core.spring
import androidx.compose.animation.core.tween
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.interaction.PressInteraction
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.drawWithCache
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.center
import androidx.compose.ui.geometry.isSpecified
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Shape
import androidx.compose.ui.graphics.drawOutline
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.drawscope.scale
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.flow.collectLatest
import kotlinx.coroutines.flow.filterIsInstance

internal class LauncherPress(val source: MutableInteractionSource, val modifier: Modifier)

@Composable
internal fun rememberLauncherPress(
    shape: Shape = MaterialTheme.shapes.medium,
    filled: Boolean = false,
): LauncherPress {
    val source = remember { MutableInteractionSource() }
    val depth = remember { Animatable(0f) }
    var origin by remember { mutableStateOf(Offset.Unspecified) }
    val light = if (filled) MaterialTheme.colorScheme.onSurface else MaterialTheme.colorScheme.primary

    // Observe the control's own interactions so a drag can still cancel the click.
    LaunchedEffect(source) {
        source.interactions.filterIsInstance<PressInteraction>().collectLatest { event ->
            when (event) {
                is PressInteraction.Press -> {
                    origin = event.pressPosition
                    depth.animateTo(1f, tween(90))
                }
                is PressInteraction.Release -> {
                    // A scrollable can deliver a quick tap's press and release in one frame.
                    if (depth.value < 0.6f) depth.animateTo(0.6f, tween(45))
                    depth.animateTo(0f, spring(dampingRatio = 0.62f, stiffness = 480f))
                }
                is PressInteraction.Cancel -> depth.animateTo(0f, tween(80))
            }
        }
    }

    // Scale the drawing only. Hit testing and the surrounding layout stay fixed.
    val modifier = Modifier.drawWithCache {
        val outline = shape.createOutline(size, layoutDirection, this)
        val glow = Brush.radialGradient(
            colors = listOf(light, light.copy(alpha = 0.15f)),
            center = if (origin.isSpecified) origin else size.center,
            radius = size.maxDimension * 0.72f,
        )
        val rim = Stroke(1.dp.toPx())
        onDrawWithContent {
            val amount = depth.value
            if (amount == 0f) {
                drawContent()
            } else {
                scale(1f - 0.035f * amount) {
                    this@onDrawWithContent.drawContent()
                    if (amount > 0f) {
                        drawOutline(outline, glow, alpha = amount * if (filled) 0.32f else 0.18f)
                        drawOutline(outline, light, alpha = amount * 0.6f, style = rim)
                    }
                }
            }
        }
    }.clip(shape)
    return LauncherPress(source, modifier)
}

@Composable
internal fun LauncherTextButton(label: Int, action: () -> Unit) {
    val press = rememberLauncherPress(CircleShape)
    TextButton(action, modifier = press.modifier, interactionSource = press.source) {
        Text(stringResource(label))
    }
}
