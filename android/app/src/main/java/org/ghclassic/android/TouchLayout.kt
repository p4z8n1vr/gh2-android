package org.ghclassic.android

import kotlin.math.roundToInt

// Positions are measured in ten-thousandths of the usable screen, before
// mirroring. Unmoved keys keep their edge anchors on different aspect ratios.
internal data class Placement(
    val x: Int = -1,
    val y: Int = -1,
    val size: Int = 100,
    val opacity: Int = 100,
    val visible: Boolean = true,
)

internal data class TouchLayout(
    val keys: List<Placement> = List(COUNT) { Placement() },
    val opacity: Int = 65,
    val mirrored: Boolean = false,
    val labels: Boolean = true,
    val haptics: Boolean = false,
    val snap: Boolean = false,
) {
    fun alpha(id: Int) = keys[id].opacity * opacity / 10000f

    fun change(id: Int, value: Placement): TouchLayout {
        val next = keys.toMutableList()
        next[id] = value
        return if (next.any { it.visible }) copy(keys = next) else this
    }

    fun encode(): String = buildString {
        append(listOf("v1", opacity, mirrored, labels, haptics, snap).joinToString(","))
        for (key in keys) {
            append(';')
            append(listOf(key.x, key.y, key.size, key.opacity, key.visible).joinToString(","))
        }
    }

    companion object {
        const val COUNT = 10
        const val WHAMMY = COUNT - 1

        fun decode(encoded: String?): TouchLayout {
            if (encoded == null || encoded.length > 1024) return TouchLayout()
            return try {
                val rows = encoded.split(';')
                require(rows.size == COUNT + 1)
                val options = rows.first().split(',')
                require(options.size == 6 && options[0] == "v1")
                val keys = rows.drop(1).map { row ->
                    val values = row.split(',')
                    require(values.size == 5)
                    val x = values[0].toInt()
                    val y = values[1].toInt()
                    require((x == -1 && y == -1) || (x in 0..10000 && y in 0..10000))
                    Placement(x, y, values[2].toInt().coerceIn(50, 175),
                        values[3].toInt().coerceIn(10, 100), values[4].toBooleanStrict())
                }
                require(keys.any { it.visible })
                TouchLayout(keys, options[1].toInt().coerceIn(10, 100), options[2].toBooleanStrict(),
                    options[3].toBooleanStrict(), options[4].toBooleanStrict(), options[5].toBooleanStrict())
            } catch (_: IllegalArgumentException) {
                TouchLayout()
            }
        }
    }
}

internal data class ButtonBounds(val x: Float, val y: Float, val width: Float, val height: Float, val unit: Float) {
    val left get() = x - width / 2
    val top get() = y - height / 2
    val right get() = x + width / 2
    val bottom get() = y + height / 2
    val trackStart get() = left + 0.2f * unit
    val trackEnd get() = right - 0.2f * unit
}

// Coordinates in this class exclude the cutout and system gesture margins.
// Drawing, editing and multi-pointer input share these exact rectangles.
internal class TouchGeometry(val layout: TouchLayout, val width: Float, val height: Float, density: Float) {
    private val base = minOf(72f * density, width / 7.5f, height / 4f)
    val gridStep = base / 4
    val buttons = List(TouchLayout.COUNT) { id ->
        val key = layout.keys[id]
        val wide = when (id) {
            5, 6, 8 -> 1.5f
            TouchLayout.WHAMMY -> 2.1f
            else -> 1f
        }
        val tall = if (id == 8) 0.8f else 1f
        val unit = minOf(base * key.size / 100f, width / wide, height / tall)
        val w = wide * unit
        val h = tall * unit
        val anchorX = when (id) {
            in 0..4 -> (id + 0.6f) * base
            7 -> 0.6f * base
            else -> width - (0.1f + wide / 2) * base
        }
        val anchorY = when (id) {
            5, 7 -> height - 1.6f * base
            8 -> 0.4f * base
            TouchLayout.WHAMMY -> height - 2.6f * base
            else -> height - 0.6f * base
        }
        val x = if (key.x < 0) anchorX else width * key.x / 10000f
        val y = if (key.y < 0) anchorY else height * key.y / 10000f
        ButtonBounds(
            (if (layout.mirrored) width - x else x).coerceIn(w / 2, width - w / 2),
            y.coerceIn(h / 2, height - h / 2), w, h, unit,
        )
    }

    fun move(id: Int, x: Float, y: Float): TouchLayout {
        val button = buttons[id]
        fun position(center: Float, span: Float, length: Float): Int {
            val target = if (layout.snap) (center / gridStep).roundToInt() * gridStep else center
            return (target.coerceIn(span / 2, length - span / 2) * 10000f / length).roundToInt()
        }
        val px = position(x, button.width, width)
        return layout.change(id, layout.keys[id].copy(
            x = if (layout.mirrored) 10000 - px else px,
            y = position(y, button.height, height),
        ))
    }

    fun hit(x: Float, y: Float): Int {
        var best = -1
        var distance = Float.MAX_VALUE
        for (id in buttons.indices) {
            val b = buttons[id]
            if (!layout.keys[id].visible || x < b.left || x >= b.right || y < b.top || y >= b.bottom) continue
            // Prefer the nearer center when enlarged controls overlap.
            val dx = (x - b.x) / b.width
            val dy = (y - b.y) / b.height
            val score = dx * dx + dy * dy
            if (score <= distance) {
                best = id
                distance = score
            }
        }
        return best
    }
}

/** Rebuild from the pointers still down in each event, including slides between frets. */
internal class TouchInput {
    var mask = 0
        private set
    var whammy = 0f
        private set

    fun clear() {
        mask = 0
        whammy = 0f
    }

    fun add(geometry: TouchGeometry, x: Float, y: Float) {
        when (val id = geometry.hit(x, y)) {
            -1 -> return
            TouchLayout.WHAMMY -> {
                val bar = geometry.buttons[id]
                val bend = (x - bar.trackStart) / (bar.trackEnd - bar.trackStart)
                whammy = maxOf(whammy, bend.coerceIn(0f, 1f))
            }
            else -> mask = mask or (1 shl id)
        }
    }
}
