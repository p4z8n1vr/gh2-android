package org.ghclassic.android

import org.junit.Assert.*
import org.junit.Test

class TouchLayoutTest {
    private val defaults = TouchLayout()

    @Test fun defaultControlsAreReachableAndSeparate() {
        for ((width, height) in listOf(854f to 480f, 2400f to 1080f, 800f to 1200f, 400f to 160f)) {
            for (mirror in listOf(true, false)) {
                val geo = TouchGeometry(defaults.copy(mirrored = mirror), width, height, 3f)
                geo.buttons.forEachIndexed { i, b ->
                    assertEquals(i, geo.hit(b.x, b.y))
                    assertTrue(b.left >= 0 && b.top >= 0 && b.right <= width && b.bottom <= height)
                    geo.buttons.take(i).forEach { other ->
                        assertTrue(b.left >= other.right - .01f || b.right <= other.left + .01f ||
                            b.top >= other.bottom - .01f || b.bottom <= other.top + .01f)
                    }
                }
            }
        }
    }

    @Test fun roundTripAndResize() {
        val initial = defaults.copy(mirrored = true, labels = false, haptics = true, opacity = 37)
            .change(0, Placement(size = 160, opacity = 70))
            .change(2, Placement(visible = false))
        val moved = TouchGeometry(initial, 1000f, 600f, 1f).move(0, 300f, 300f)
        val restored = TouchLayout.decode(moved.encode())
        assertEquals(moved, restored)
        val geo = TouchGeometry(restored, 2000f, 800f, 2f)
        assertEquals(600f, geo.buttons[0].x, .01f)
        assertEquals(400f, geo.buttons[0].y, .01f)
        assertEquals(0, geo.hit(600f, 400f))
        assertEquals(-1, geo.hit(geo.buttons[2].x, geo.buttons[2].y))
        assertEquals(1400f, TouchGeometry(restored.copy(mirrored = false), 2000f, 800f, 2f).buttons[0].x, .01f)
    }

    @Test fun oversizedWhammyStaysOnScreenAndSnapIsOptional() {
        val bar = TouchLayout.WHAMMY
        val initial = defaults.change(bar, Placement(size = 175))
        val moved = TouchGeometry(initial, 1000f, 400f, 1f).move(bar, 5000f, -5000f)
        val b = TouchGeometry(moved, 1000f, 400f, 1f).buttons[bar]
        assertEquals(1000f, b.right, .1f)
        assertEquals(0f, b.top, .1f)
        val snapped = TouchGeometry(initial.copy(snap = true), 1000f, 400f, 1f).move(1, 179f, 107f)
        assertEquals(1800, snapped.keys[1].x)
        assertEquals(2700, snapped.keys[1].y)
    }

    @Test fun invalidPreferencesAndInvisibleLayoutAreRecoverable() {
        for (invalid in listOf(null, "", "v1;bad", defaults.encode().replace("100", "bad"),
            defaults.encode().replace(",true;", ",false;").replace(",true", ",false"))) {
            assertEquals(defaults, TouchLayout.decode(invalid))
        }
        var layout = defaults
        repeat(TouchLayout.COUNT) { layout = layout.change(it, Placement(visible = false)) }
        assertEquals(1, layout.keys.count { it.visible })
    }
}
