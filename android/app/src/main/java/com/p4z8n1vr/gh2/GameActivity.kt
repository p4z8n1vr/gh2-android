package com.p4z8n1vr.gh2

import android.app.Activity
import android.content.Intent
import android.content.pm.ActivityInfo
import android.content.res.Configuration
import android.hardware.input.InputManager
import android.os.Bundle
import android.os.Process
import android.os.SystemClock
import android.view.ViewGroup.LayoutParams.MATCH_PARENT
import android.view.View
import android.view.WindowManager
import android.widget.FrameLayout
import android.widget.Toast
import android.window.OnBackInvokedCallback
import android.window.OnBackInvokedDispatcher
import androidx.core.view.isVisible
import org.libsdl.app.SDLActivity

internal fun gameOrientation(multiWindow: Boolean) =
    if (multiWindow) ActivityInfo.SCREEN_ORIENTATION_UNSPECIFIED
    else ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE

internal fun Activity.applyGameOrientation(multiWindow: Boolean = isInMultiWindowMode) {
    val orientation = gameOrientation(multiWindow)
    if (requestedOrientation != orientation) requestedOrientation = orientation
}

class GameActivity : SDLActivity(), InputManager.InputDeviceListener {
    private val inputs by lazy { getSystemService(InputManager::class.java) }
    private lateinit var editControls: View
    private lateinit var controls: TouchControls
    private lateinit var panel: PerformancePanel
    private var exitDeadline = 0L
    private var exitToast: Toast? = null

    // Android invokes this only for a completed Back gesture or button press.
    private val confirmExit = OnBackInvokedCallback {
        if (isFinishing) return@OnBackInvokedCallback
        val now = SystemClock.elapsedRealtime()
        exitToast?.cancel()
        if (now < exitDeadline) {
            finish()
        } else {
            exitDeadline = now + EXIT_CONFIRMATION_MS
            exitToast = Toast.makeText(this, R.string.back_again_to_exit, Toast.LENGTH_SHORT).also { it.show() }
        }
    }

    private external fun movePanel(x: Float, y: Float)

    // Called by the renderer only when the panel changes size or visibility.
    private fun setPanelSize(width: Float, height: Float) {
        runOnUiThread { panel.setPanelSize(width, height) }
    }

    override fun setOrientationBis(w: Int, h: Int, resizable: Boolean, hint: String?) {
        applyGameOrientation()
    }

    override fun onMultiWindowModeChanged(isInMultiWindowMode: Boolean, newConfig: Configuration) {
        super.onMultiWindowModeChanged(isInMultiWindowMode, newConfig)
        applyGameOrientation(isInMultiWindowMode)
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        if (mBrokenLibraries) return
        applyGameOrientation()
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        val fps = intent.getIntExtra(FPS, 60)
        display?.let { screen ->
            val current = screen.mode
            val rates = screen.supportedModes.filter {
                it.physicalWidth == current.physicalWidth && it.physicalHeight == current.physicalHeight
            }.map { it.refreshRate }
            val preferred = rates.filter { it >= fps - 0.5f }.minOrNull() ?: rates.maxOrNull()
            if (preferred != null) window.attributes = window.attributes.apply { preferredRefreshRate = preferred }
        }
        // Place the overlay directly above SDL's SurfaceView in the same layout.
        val overlay = layoutInflater.inflate(R.layout.game_overlay, mLayout, false) as FrameLayout
        controls = TouchControls(this)
        overlay.addView(controls, 0, FrameLayout.LayoutParams(MATCH_PARENT, MATCH_PARENT))
        editControls = overlay.findViewById(R.id.edit_controls)
        editControls.setOnClickListener {
            startActivity(Intent(this, TouchEditorActivity::class.java))
        }
        panel = PerformancePanel(overlay, ::movePanel)
        mLayout.addView(overlay)
    }

    override fun onResume() {
        super.onResume()
        if (!::controls.isInitialized) return
        onBackInvokedDispatcher.registerOnBackInvokedCallback(OnBackInvokedDispatcher.PRIORITY_DEFAULT, confirmExit)
        controls.configure(TouchLayout.decode(touchPreferences.getString(TOUCH_LAYOUT, null)), false, -1)
        inputs.registerInputDeviceListener(this, null)
        updateControls()
    }

    override fun onPause() {
        if (::controls.isInitialized) {
            onBackInvokedDispatcher.unregisterOnBackInvokedCallback(confirmExit)
            exitToast?.cancel()
            exitToast = null
            exitDeadline = 0L
            inputs.unregisterInputDeviceListener(this)
            controls.reset()
        }
        super.onPause()
    }

    override fun onInputDeviceAdded(deviceId: Int) = updateControls()
    override fun onInputDeviceRemoved(deviceId: Int) = updateControls()
    override fun onInputDeviceChanged(deviceId: Int) = updateControls()

    private fun updateControls() {
        val connected = inputs.inputDeviceIds.any { id ->
            inputs.getInputDevice(id)?.isPlayableGamepad() == true
        }
        if (connected && controls.isVisible) controls.reset()
        controls.isVisible = !connected
        editControls.isVisible = !connected
    }

    override fun getArguments() = intent.getStringArrayExtra(ARGUMENTS) ?: emptyArray<String>()

    override fun onDestroy() {
        super.onDestroy()
        // Drop the recompiled program's globals only after SDL has stopped.
        if (isFinishing) Process.killProcess(Process.myPid())
    }

    companion object {
        private const val EXIT_CONFIRMATION_MS = 2_000L
        const val ARGUMENTS = "arguments"
        const val FPS = "fps"
        const val TOUCH_LAYOUT = "touch_layout"
    }
}
