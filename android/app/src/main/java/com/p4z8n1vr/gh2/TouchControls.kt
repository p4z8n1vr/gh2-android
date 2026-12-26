package com.p4z8n1vr.gh2

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Rect
import android.graphics.Typeface
import android.os.Bundle
import android.view.HapticFeedbackConstants
import android.view.MotionEvent
import android.view.View
import android.view.ViewConfiguration
import android.view.WindowInsets
import android.view.accessibility.AccessibilityEvent
import android.view.accessibility.AccessibilityNodeInfo
import android.widget.Button
import androidx.core.view.ViewCompat
import androidx.core.graphics.withTranslation
import androidx.core.view.accessibility.AccessibilityNodeInfoCompat
import androidx.customview.widget.ExploreByTouchHelper
import kotlin.math.roundToInt

/** Shared by SDL and the editor. The editor never loads or calls JNI. */
internal class TouchControls @JvmOverloads constructor(
    context: Context,
    initial: TouchLayout = TouchLayout(),
    private val preview: Boolean = false,
) : View(context) {
    // Button order matches host/android_touch.h. Whammy is a separate axis.
    private val labels = resources.getStringArray(R.array.touch_labels)
    private val bar = TouchLayout.WHAMMY
    private val colors = resources.getIntArray(R.array.touch_colors)
    private val fill = context.getColor(R.color.control_fill)
    private val grid = context.getColor(R.color.grid)
    private val paint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        textAlign = Paint.Align.CENTER
        typeface = Typeface.DEFAULT_BOLD
    }
    private var settings = initial
    private var geometry: TouchGeometry? = null
    private var held = 0
    private var whammy = 0f
    private val input = TouchInput()
    private var editing = preview
    private var selected = -1
    var onSelect: (Int) -> Unit = {}
    var onChange: (TouchLayout) -> Unit = {}
    var onDragging: (Boolean) -> Unit = {}
    var onAreaChanged: (Int, Int) -> Unit = { _, _ -> }

    private external fun setButtons(mask: Int, whammy: Float)

    private fun buttonAt(x: Float, y: Float) =
        geometry?.hit(x - paddingLeft, y - paddingTop) ?: -1

    private val accessibility = object : ExploreByTouchHelper(this) {
        private val names = resources.getStringArray(R.array.touch_button_names)

        override fun getVirtualViewAt(x: Float, y: Float) =
            buttonAt(x, y).takeIf { it >= 0 } ?: INVALID_ID

        override fun getVisibleVirtualViews(ids: MutableList<Int>) {
            if (geometry != null) settings.keys.indices.filterTo(ids) { settings.keys[it].visible }
        }

        override fun onPopulateNodeForVirtualView(id: Int, node: AccessibilityNodeInfoCompat) {
            node.className = Button::class.java.name
            node.contentDescription = names[id]
            node.isClickable = true
            node.addAction(AccessibilityNodeInfoCompat.AccessibilityActionCompat.ACTION_CLICK)
            val b = geometry?.buttons?.get(id)
            val bounds = if (b == null) Rect() else Rect(
                b.left.roundToInt(), b.top.roundToInt(), b.right.roundToInt(), b.bottom.roundToInt(),
            ).apply { offset(paddingLeft, paddingTop) }
            setBoundsInScreenFromBoundsInParent(node, bounds)
        }

        override fun onPerformActionForVirtualView(id: Int, action: Int, arguments: Bundle?): Boolean {
            if (action != AccessibilityNodeInfo.ACTION_CLICK || id !in labels.indices || !settings.keys[id].visible) return false
            if (editing) {
                onSelect(id)
            } else if (!preview) {
                // The input bridge latches short taps until the next guest poll.
                if (id == bar) setButtons(held, 1f) else setButtons(held or (1 shl id), whammy)
                setButtons(held, whammy)
            }
            sendEventForVirtualView(id, AccessibilityEvent.TYPE_VIEW_CLICKED)
            return true
        }
    }

    init {
        ViewCompat.setAccessibilityDelegate(this, accessibility)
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
        measureControls()
        geometry?.let { onAreaChanged(it.width.toInt(), it.height.toInt()) }
    }

    private fun measureControls() {
        val w = width - paddingLeft - paddingRight
        val h = height - paddingTop - paddingBottom
        geometry = if (w > 0 && h > 0) {
            TouchGeometry(settings, w.toFloat(), h.toFloat(), resources.displayMetrics.density)
        } else null
        accessibility.invalidateRoot()
        invalidate()
    }

    fun configure(layout: TouchLayout, edit: Boolean, highlight: Int) {
        if (settings != layout) {
            settings = layout
            measureControls()
        }
        if (editing != edit || selected != highlight) {
            if (editing != edit) reset()
            editing = edit
            selected = highlight
            invalidate()
        }
    }

    override fun onDraw(canvas: Canvas) {
        val area = geometry ?: return
        canvas.withTranslation(paddingLeft.toFloat(), paddingTop.toFloat()) {
            if (dragging && settings.snap) {
                paint.color = grid
                paint.strokeWidth = resources.displayMetrics.density
                for (i in 0..(area.width / area.gridStep).toInt()) {
                    val x = i * area.gridStep
                    drawLine(x, 0f, x, area.height, paint)
                }
                for (i in 0..(area.height / area.gridStep).toInt()) {
                    val y = i * area.gridStep
                    drawLine(0f, y, area.width, y, paint)
                }
            }
            drawButtons(this, area.buttons)
        }
    }

    private fun drawButtons(canvas: Canvas, buttons: List<ButtonBounds>) {
        for (i in buttons.indices) {
            val key = settings.keys[i]
            if (!key.visible) continue
            val b = buttons[i]
            val unit = b.unit
            val down = if (i == bar) whammy > 0f else (held and (1 shl i)) != 0
            val color = colors[i] or Color.BLACK
            val opacity = settings.alpha(i)
            val highlighted = editing && (if (dragging) target else selected) == i
            val gap = unit * 0.05f
            val radius = if (i < 5) unit / 2 else unit * 0.25f
            paint.style = Paint.Style.FILL
            paint.color = if (down) color else fill
            paint.alpha = ((if (down) 255 else 160) * opacity).roundToInt()
            canvas.drawRoundRect(b.left + gap, b.top + gap, b.right - gap, b.bottom - gap, radius, radius, paint)
            paint.color = color
            paint.alpha = (255 * opacity).roundToInt()
            paint.style = Paint.Style.STROKE
            paint.strokeWidth = unit * 0.045f
            canvas.drawRoundRect(b.left + gap, b.top + gap, b.right - gap, b.bottom - gap, radius, radius, paint)
            paint.style = Paint.Style.FILL
            paint.color = if (down) Color.BLACK else color
            paint.alpha = (255 * opacity).roundToInt()
            paint.textSize = unit * if (i >= 8) 0.28f else 0.44f
            if (settings.labels || highlighted) {
                canvas.drawText(labels[i], b.x, b.y - (paint.ascent() + paint.descent()) / 2, paint)
            }
            if (i == bar) {
                val left = b.trackStart
                val right = b.trackEnd
                val y = b.bottom - 0.23f * unit
                paint.strokeWidth = unit * 0.025f
                canvas.drawLine(left, y, right, y, paint)
                canvas.drawCircle(left + whammy * (right - left), y, 0.07f * unit, paint)
            }
            if (highlighted) {
                paint.color = Color.WHITE
                paint.style = Paint.Style.STROKE
                paint.strokeWidth = unit * 0.025f
                canvas.drawRoundRect(b.left, b.top, b.right, b.bottom, radius, radius, paint)
            }
        }
    }

    private val slop = ViewConfiguration.get(context).scaledTouchSlop
    private var pointerId = -1
    private var target = -1
    private var downX = 0f
    private var downY = 0f
    private var dragging = false
    private var original: TouchGeometry? = null

    private fun editTouch(event: MotionEvent): Boolean {
        if (event.actionMasked == MotionEvent.ACTION_DOWN) {
            pointerId = event.getPointerId(0)
            target = buttonAt(event.x, event.y)
            downX = event.x
            downY = event.y
            original = geometry
            return true
        }
        val start = original ?: return true
        if (event.actionMasked == MotionEvent.ACTION_CANCEL) {
            if (dragging) onChange(start.layout)
            finishDrag()
            return true
        }
        val index = event.findPointerIndex(pointerId)
        if (index < 0) return true
        val dx = event.getX(index) - downX
        val dy = event.getY(index) - downY
        val moved = dx * dx + dy * dy > slop * slop
        if (target >= 0 && (moved || dragging)) {
            if (!dragging) {
                dragging = true
                onDragging(true)
                invalidate()
            }
            val button = start.buttons[target]
            onChange(start.move(target, button.x + dx, button.y + dy))
        }
        if (event.actionMasked == MotionEvent.ACTION_UP ||
            (event.actionMasked == MotionEvent.ACTION_POINTER_UP && event.actionIndex == index)
        ) {
            if (!dragging && !moved) onSelect(target)
            finishDrag()
        }
        return true
    }

    private fun finishDrag() {
        if (dragging) {
            onDragging(false)
            invalidate()
        }
        dragging = false
        original = null
        pointerId = -1
    }

    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(event: MotionEvent): Boolean {
        if (editing) return editTouch(event)
        if (event.actionMasked == MotionEvent.ACTION_CANCEL) {
            reset()
            return true
        }
        // Deliver slides between frets without waiting for the next UI frame.
        if (!preview && event.actionMasked == MotionEvent.ACTION_DOWN) requestUnbufferedDispatch(event)
        val released = when (event.actionMasked) {
            MotionEvent.ACTION_UP, MotionEvent.ACTION_POINTER_UP -> event.actionIndex
            else -> -1
        }
        // A single tap on empty space can uncover buttons under the preview toolbar.
        if (preview) {
            when (event.actionMasked) {
                MotionEvent.ACTION_DOWN -> {
                    downX = event.x
                    downY = event.y
                    blankTap = buttonAt(downX, downY) < 0
                }
                MotionEvent.ACTION_POINTER_DOWN -> blankTap = false
                MotionEvent.ACTION_MOVE, MotionEvent.ACTION_UP -> {
                    val dx = event.x - downX
                    val dy = event.y - downY
                    if (dx * dx + dy * dy > slop * slop || buttonAt(event.x, event.y) >= 0) blankTap = false
                    if (blankTap && event.actionMasked == MotionEvent.ACTION_UP) onSelect(-1)
                }
            }
        }
        input.clear()
        val area = geometry
        for (pointer in 0 until event.pointerCount) {
            if (pointer == released || area == null) continue
            input.add(area, event.getX(pointer) - paddingLeft, event.getY(pointer) - paddingTop)
        }
        val next = input.mask
        val bend = input.whammy
        if (next != held || bend != whammy) {
            if (!preview) setButtons(next, bend)
            if (settings.haptics && ((next and held.inv()) != 0 || (bend > 0f && whammy == 0f))) {
                performHapticFeedback(HapticFeedbackConstants.KEYBOARD_TAP)
            }
            held = next
            whammy = bend
            invalidate()
        }
        return true
    }

    private var blankTap = false

    fun reset() {
        blankTap = false
        finishDrag()
        held = 0
        whammy = 0f
        if (!preview) setButtons(-1, 0f)
        invalidate()
    }
}
