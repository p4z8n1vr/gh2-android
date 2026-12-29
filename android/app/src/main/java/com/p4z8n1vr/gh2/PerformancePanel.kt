package com.p4z8n1vr.gh2

import android.annotation.SuppressLint
import android.graphics.Insets
import android.view.MotionEvent
import android.view.View
import android.view.WindowInsets
import android.widget.FrameLayout
import androidx.core.content.edit
import androidx.core.view.isVisible
import kotlin.math.roundToInt

// The renderer draws the panel. The target covers just its pixels so Android can
// route simultaneous fingers on the frets and the panel to separate targets.
internal class PerformancePanel(
    private val host: FrameLayout,
    private val move: (Float, Float) -> Unit,
) {
    private val prefs = host.context.touchPreferences
    private var horizontal = prefs.getFloat("panel_x", 0.01f)
    private var vertical = prefs.getFloat("panel_y", 0.02f)
    private var safe = Insets.NONE
    private var widthFraction = 0f
    private var heightFraction = 0f
    private var pointer = MotionEvent.INVALID_POINTER_ID
    private var grabX = 0f
    private var grabY = 0f

    // Only a drag has meaning on the statistics panel.
    @SuppressLint("ClickableViewAccessibility")
    private val target = View(host.context).apply {
        isVisible = false
        setOnTouchListener { _, event -> drag(event) }
    }

    init {
        host.addView(target, FrameLayout.LayoutParams(0, 0))
        host.addOnLayoutChangeListener { _, _, _, _, _, _, _, _, _ -> resize() }
        host.setOnApplyWindowInsetsListener { _, insets ->
            safe = insets.getInsets(WindowInsets.Type.displayCutout() or WindowInsets.Type.systemGestures())
            resize()
            insets
        }
    }

    fun setPanelSize(width: Float, height: Float) {
        widthFraction = width
        heightFraction = height
        target.isVisible = width > 0f && height > 0f
        if (!target.isVisible) pointer = MotionEvent.INVALID_POINTER_ID
        resize()
    }

    private val travelX get() = (host.width - safe.left - safe.right - target.layoutParams.width).coerceAtLeast(0)
    private val travelY get() = (host.height - safe.top - safe.bottom - target.layoutParams.height).coerceAtLeast(0)

    private fun resize() {
        if (!target.isVisible || host.width == 0 || host.height == 0) return
        val w = (widthFraction * host.width).roundToInt()
        val h = (heightFraction * host.height).roundToInt()
        if (target.layoutParams.width != w || target.layoutParams.height != h) {
            target.layoutParams = FrameLayout.LayoutParams(w, h)
        }
        place()
    }

    private fun place() {
        if (host.width == 0 || host.height == 0) return
        target.x = (safe.left + horizontal * travelX).coerceAtMost((host.width - target.layoutParams.width).toFloat())
        target.y = (safe.top + vertical * travelY).coerceAtMost((host.height - target.layoutParams.height).toFloat())
        move(target.x / host.width, target.y / host.height)
    }

    private fun drag(event: MotionEvent): Boolean {
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                pointer = event.getPointerId(0)
                grabX = event.x
                grabY = event.y
            }
            MotionEvent.ACTION_CANCEL -> pointer = MotionEvent.INVALID_POINTER_ID
            MotionEvent.ACTION_MOVE, MotionEvent.ACTION_POINTER_UP, MotionEvent.ACTION_UP -> {
                val index = event.findPointerIndex(pointer)
                if (index < 0 || (event.actionMasked != MotionEvent.ACTION_MOVE && index != event.actionIndex)) return true
                if (travelX > 0) horizontal = ((target.x + event.getX(index) - grabX - safe.left) / travelX).coerceIn(0f, 1f)
                if (travelY > 0) vertical = ((target.y + event.getY(index) - grabY - safe.top) / travelY).coerceIn(0f, 1f)
                place()
                if (event.actionMasked != MotionEvent.ACTION_MOVE) {
                    pointer = MotionEvent.INVALID_POINTER_ID
                    prefs.edit {
                        putFloat("panel_x", horizontal)
                        putFloat("panel_y", vertical)
                    }
                }
            }
        }
        return true
    }
}
