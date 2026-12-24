package org.ghclassic.android

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Rect
import android.graphics.RectF
import android.graphics.Typeface
import android.os.Bundle
import android.view.MotionEvent
import android.view.View
import android.view.WindowInsets
import android.view.accessibility.AccessibilityEvent
import android.view.accessibility.AccessibilityNodeInfo
import android.widget.Button
import androidx.core.view.ViewCompat
import androidx.core.view.accessibility.AccessibilityNodeInfoCompat
import androidx.customview.widget.ExploreByTouchHelper

/** Touch layer above SDL's SurfaceView. Chords and a strum can be held together. */
class TouchControls(context: Context) : View(context) {
    // Button order matches host/android_touch.h. Whammy is a separate axis.
    private val labels = arrayOf("1", "2", "3", "4", "5", "↑", "↓", "★", "Start", "Whammy")
    private val bar = labels.lastIndex
    private val colors = intArrayOf(
        0x62E498, 0xFF696C, 0xFFE16A, 0x6DB8FF, 0xFFA755,
        0xF0F1FF, 0xF0F1FF, 0xB5F3FF, 0xF0F1FF, 0xB5F3FF,
    )
    private val buttons = Array(labels.size) { RectF() }
    private val paint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        textAlign = Paint.Align.CENTER
        typeface = Typeface.DEFAULT_BOLD
    }
    private var held = 0
    private var whammy = 0f
    private var unit = 0f

    private external fun setButtons(mask: Int, whammy: Float)

    private fun buttonAt(x: Float, y: Float) = buttons.indexOfFirst { it.contains(x, y) }

    private val accessibility = object : ExploreByTouchHelper(this) {
        private val names = resources.getStringArray(R.array.touch_button_names)

        override fun getVirtualViewAt(x: Float, y: Float) =
            buttonAt(x, y).takeIf { it >= 0 } ?: INVALID_ID

        override fun getVisibleVirtualViews(ids: MutableList<Int>) {
            if (unit > 0f) ids.addAll(buttons.indices)
        }

        override fun onPopulateNodeForVirtualView(id: Int, node: AccessibilityNodeInfoCompat) {
            node.className = Button::class.java.name
            node.contentDescription = names[id]
            node.isClickable = true
            node.addAction(AccessibilityNodeInfoCompat.AccessibilityActionCompat.ACTION_CLICK)
            setBoundsInScreenFromBoundsInParent(node, Rect().also { buttons[id].roundOut(it) })
        }

        override fun onPerformActionForVirtualView(id: Int, action: Int, arguments: Bundle?): Boolean {
            if (action != AccessibilityNodeInfo.ACTION_CLICK || id !in buttons.indices) return false
            // The input bridge latches a short tap until the next guest poll.
            if (id == bar) setButtons(held, 1f) else setButtons(held or (1 shl id), whammy)
            setButtons(held, whammy)
            sendEventForVirtualView(id, AccessibilityEvent.TYPE_VIEW_CLICKED)
            return true
        }
    }

    init {
        ViewCompat.setAccessibilityDelegate(this, accessibility)
        // Keep physical keyboard and controller focus on SDL's surface.
        isFocusable = false
    }

    override fun dispatchHoverEvent(event: MotionEvent) =
        accessibility.dispatchHoverEvent(event) || super.dispatchHoverEvent(event)

    override fun onApplyWindowInsets(insets: WindowInsets): WindowInsets {
        val safe = insets.getInsets(WindowInsets.Type.displayCutout() or WindowInsets.Type.systemGestures())
        setPadding(safe.left, safe.top, safe.right, safe.bottom)
        return insets
    }

    override fun onLayout(changed: Boolean, left: Int, top: Int, right: Int, bottom: Int) {
        val w = width - paddingLeft - paddingRight
        val h = height - paddingTop - paddingBottom
        unit = minOf(72f * resources.displayMetrics.density, w / 7.5f, h / 4f)
        val x = paddingLeft + 0.1f * unit
        val y = height - paddingBottom - 0.1f * unit
        val edge = width - paddingRight - 0.1f * unit
        for (i in 0..4) buttons[i].set(x + i * unit, y - unit, x + (i + 1) * unit, y)
        buttons[5].set(edge - 1.5f * unit, y - 2 * unit, edge, y - unit)
        buttons[6].set(edge - 1.5f * unit, y - unit, edge, y)
        buttons[7].set(x, y - 2 * unit, x + unit, y - unit)
        buttons[8].set(edge - 1.5f * unit, paddingTop.toFloat(), edge, paddingTop + 0.8f * unit)
        buttons[bar].set(edge - 2.1f * unit, y - 3 * unit, edge, y - 2 * unit)
        accessibility.invalidateRoot()
    }

    override fun onDraw(canvas: Canvas) {
        for ((i, rect) in buttons.withIndex()) {
            val down = if (i == bar) whammy > 0f else (held and (1 shl i)) != 0
            val color = colors[i] or Color.BLACK
            val gap = unit * 0.05f
            val radius = if (i < 5) unit / 2 else unit * 0.25f
            paint.style = Paint.Style.FILL
            paint.color = if (down) color else 0xA0101018.toInt()
            canvas.drawRoundRect(rect.left + gap, rect.top + gap, rect.right - gap, rect.bottom - gap, radius, radius, paint)
            paint.color = color
            paint.style = Paint.Style.STROKE
            paint.strokeWidth = unit * 0.045f
            canvas.drawRoundRect(rect.left + gap, rect.top + gap, rect.right - gap, rect.bottom - gap, radius, radius, paint)
            paint.style = Paint.Style.FILL
            paint.color = if (down) Color.BLACK else color
            paint.textSize = unit * if (i >= 8) 0.28f else 0.44f
            canvas.drawText(labels[i], rect.centerX(), rect.centerY() - (paint.ascent() + paint.descent()) / 2, paint)
            if (i == bar) {
                val left = rect.left + 0.2f * unit
                val right = rect.right - 0.2f * unit
                val y = rect.bottom - 0.23f * unit
                paint.strokeWidth = unit * 0.025f
                canvas.drawLine(left, y, right, y, paint)
                canvas.drawCircle(left + whammy * (right - left), y, 0.07f * unit, paint)
            }
        }
    }

    // Each virtual button above has its own click action. Physical touches
    // must track chords and glissandos, including moves between buttons.
    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(event: MotionEvent): Boolean {
        if (event.actionMasked == MotionEvent.ACTION_CANCEL) {
            reset()
            return true
        }
        val released = when (event.actionMasked) {
            MotionEvent.ACTION_UP, MotionEvent.ACTION_POINTER_UP -> event.actionIndex
            else -> -1
        }
        var next = 0
        var bend = 0f
        for (pointer in 0 until event.pointerCount) {
            if (pointer == released) continue
            val x = event.getX(pointer)
            val button = buttonAt(x, event.getY(pointer))
            if (button == bar) {
                val rect = buttons[bar]
                val fraction = (x - rect.left - 0.2f * unit) / (rect.width() - 0.4f * unit)
                bend = maxOf(bend, fraction.coerceIn(0f, 1f))
            } else if (button >= 0) {
                next = next or (1 shl button)
            }
        }
        if (next != held || bend != whammy) {
            held = next
            whammy = bend
            setButtons(next, bend)
            invalidate()
        }
        return true
    }

    fun reset() {
        held = 0
        whammy = 0f
        setButtons(-1, 0f)
        invalidate()
    }
}
