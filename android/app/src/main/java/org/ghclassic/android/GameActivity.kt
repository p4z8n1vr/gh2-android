package org.ghclassic.android

import android.os.Process
import org.libsdl.app.SDLActivity

class GameActivity : SDLActivity() {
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
        const val HD = "hd"
    }
}
