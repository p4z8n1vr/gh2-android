package org.ghclassic.android

import org.junit.Assert.*
import org.junit.Test

class TouchLayoutTest {
    private val defaults = TouchLayout()

    @Test fun opacityIsRelativeAndIndependentOfHitTesting() {
        val layout = defaults.change(0, Placement(opacity = 50))
        assertEquals(.65f, layout.alpha(1), .001f)
        assertEquals(.325f, layout.alpha(0), .001f)
        val dim = layout.copy(opacity = 10).change(0, Placement(opacity = 10))
        assertEquals(.01f, dim.alpha(0), .001f)
        val geo = TouchGeometry(dim, 900f, 400f, 1f)
        assertEquals(0, geo.hit(geo.buttons[0].x, geo.buttons[0].y))
    }

    @Test fun chordsStrummingAndMovedWhammyUseTheEditedRegions() {
        val initial = defaults.copy(mirrored = true).change(TouchLayout.WHAMMY, Placement(size = 150))
        val moved = TouchGeometry(initial, 1000f, 400f, 1f).move(TouchLayout.WHAMMY, 500f, 120f)
        val geo = TouchGeometry(TouchLayout.decode(moved.encode()), 1000f, 400f, 1f)
        val input = TouchInput()
        fun press(id: Int) = geo.buttons[id].let { input.add(geo, it.x, it.y) }
        press(0)
        press(2)
        press(6)
        press(TouchLayout.WHAMMY)
        assertEquals(0b1000101, input.mask)
        assertEquals(.5f, input.whammy, .001f)
        val bar = geo.buttons[TouchLayout.WHAMMY]
        input.add(geo, bar.right - 1, bar.y)
        assertEquals(1f, input.whammy, 0f)
        input.clear()
        press(2)
        input.add(geo, bar.left + 1, bar.y)
        assertEquals(4, input.mask)
        assertEquals(0f, input.whammy, 0f)
    }

    @Test fun overlappingButtonsPreferNearestVisibleCenter() {
        val layout = defaults.change(0, Placement(4000, 5000, 175)).change(1, Placement(4500, 5000, 175))
        val geo = TouchGeometry(layout, 1000f, 400f, 1f)
        assertEquals(0, geo.hit(410f, 200f))
        assertEquals(1, geo.hit(440f, 200f))
        val hidden = layout.change(1, layout.keys[1].copy(visible = false))
        assertEquals(0, TouchGeometry(hidden, 1000f, 400f, 1f).hit(440f, 200f))
    }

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
