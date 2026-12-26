package com.p4z8n1vr.gh2

import android.content.Intent
import android.content.pm.ActivityInfo
import android.hardware.input.InputManager
import android.os.Bundle
import android.os.Process
import android.view.InputDevice
import android.view.View
import android.view.WindowManager
import android.widget.FrameLayout
import androidx.core.view.isVisible
import org.libsdl.app.SDLActivity

class GameActivity : SDLActivity(), InputManager.InputDeviceListener {
    private val inputs by lazy { getSystemService(InputManager::class.java) }
    private lateinit var overlay: FrameLayout
    private lateinit var controls: TouchControls

    override fun setOrientationBis(w: Int, h: Int, resizable: Boolean, hint: String?) {
        requestedOrientation = ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        if (mBrokenLibraries) return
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
        val content = findViewById<FrameLayout>(android.R.id.content)
        overlay = layoutInflater.inflate(R.layout.game_overlay, content, false) as FrameLayout
        controls = TouchControls(this)
        overlay.addView(controls, 0)
        overlay.findViewById<View>(R.id.edit_controls).setOnClickListener {
            startActivity(Intent(this, TouchEditorActivity::class.java))
        }
        content.addView(overlay)
    }

    override fun onResume() {
        super.onResume()
        if (!::controls.isInitialized) return
        controls.configure(TouchLayout.decode(touchPreferences.getString(TOUCH_LAYOUT, null)), false, -1)
        inputs.registerInputDeviceListener(this, null)
        updateControls()
    }

    override fun onPause() {
        if (::controls.isInitialized) {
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
            val device = inputs.getInputDevice(id) ?: return@any false
            !device.isVirtual && (device.supportsSource(InputDevice.SOURCE_GAMEPAD) ||
                device.supportsSource(InputDevice.SOURCE_JOYSTICK))
        }
        if (connected && overlay.isVisible) controls.reset()
        overlay.isVisible = !connected
    }

    override fun getArguments() = intent.getStringArrayExtra(ARGUMENTS) ?: emptyArray<String>()

    override fun onDestroy() {
        super.onDestroy()
        // Drop the recompiled program's globals only after SDL has stopped.
        if (isFinishing) Process.killProcess(Process.myPid())
    }

    companion object {
        const val ARGUMENTS = "arguments"
        const val FPS = "fps"
        const val TOUCH_LAYOUT = "touch_layout"
    }
}
