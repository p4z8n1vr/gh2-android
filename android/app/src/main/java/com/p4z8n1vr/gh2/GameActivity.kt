package com.p4z8n1vr.gh2

import android.content.pm.ActivityInfo
import android.os.Bundle
import android.os.Process
import android.view.ViewGroup.LayoutParams
import org.libsdl.app.SDLActivity

class GameActivity : SDLActivity() {
    private var controls: TouchControls? = null

    // SDL otherwise switches resizable Vulkan windows to FULL_USER after launch.
    override fun setOrientationBis(w: Int, h: Int, resizable: Boolean, hint: String?) {
        requestedOrientation = ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        if (intent.getBooleanExtra(TOUCH, false) && !mBrokenLibraries) {
            controls = TouchControls(this, TouchLayout.decode(intent.getStringExtra(TOUCH_LAYOUT))).also {
                addContentView(it, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.MATCH_PARENT))
            }
        }
    }

    override fun onPause() {
        controls?.reset()
        super.onPause()
    }

    override fun getArguments() = buildList {
        add("--fullscreen")
        if (intent.getBooleanExtra(FAST_BOOT, false)) add("--fast-boot")
        if (intent.getBooleanExtra(HD, false)) {
            add("--res")
            add("720p")
        }
        intent.getStringExtra(DISC)?.let { add(it) }
    }.toTypedArray()

    override fun onDestroy() {
        super.onDestroy()
        // SDL has stopped its thread. The recompiled program's globals live
        // until process exit. Only this activity runs in the :game process.
        if (isFinishing) Process.killProcess(Process.myPid())
    }

    companion object {
        const val DISC = "disc"
        const val FAST_BOOT = "fast_boot"
        const val TOUCH = "touch"
        const val TOUCH_LAYOUT = "touch_layout"
        const val HD = "hd"
    }
}
