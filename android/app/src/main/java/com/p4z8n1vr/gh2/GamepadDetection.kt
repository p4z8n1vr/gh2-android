package com.p4z8n1vr.gh2

import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent

// A source flag alone can also describe built-in phone keys or a remote.
// Verify the device can actually supply gameplay input before hiding touch.
internal fun isConnectedGamepad(
    external: Boolean,
    enabled: Boolean,
    virtual: Boolean,
    controllerSource: Boolean,
    actionButtons: Int,
    stick: Boolean,
): Boolean = external && enabled && !virtual && controllerSource &&
    (actionButtons >= 2 || (actionButtons >= 1 && stick))

private val actionKeys = intArrayOf(
    KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_BUTTON_B,
    KeyEvent.KEYCODE_BUTTON_X, KeyEvent.KEYCODE_BUTTON_Y,
    KeyEvent.KEYCODE_BUTTON_C, KeyEvent.KEYCODE_BUTTON_Z,
    KeyEvent.KEYCODE_BUTTON_1, KeyEvent.KEYCODE_BUTTON_2,
    KeyEvent.KEYCODE_BUTTON_3, KeyEvent.KEYCODE_BUTTON_4,
)

internal fun InputDevice.isPlayableGamepad(): Boolean {
    val joystick = supportsSource(InputDevice.SOURCE_JOYSTICK)
    val controller = joystick || supportsSource(InputDevice.SOURCE_GAMEPAD)
    return isConnectedGamepad(
        external = isExternal,
        enabled = isEnabled,
        virtual = isVirtual,
        controllerSource = controller,
        actionButtons = if (controller) hasKeys(*actionKeys).count { it } else 0,
        stick = joystick && getMotionRange(MotionEvent.AXIS_X, InputDevice.SOURCE_JOYSTICK) != null &&
            getMotionRange(MotionEvent.AXIS_Y, InputDevice.SOURCE_JOYSTICK) != null,
    )
}
