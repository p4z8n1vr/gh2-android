package com.p4z8n1vr.gh2

import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class GamepadDetectionTest {
    @Test fun builtInInputsAndVirtualDevicesKeepTheOverlayVisible() {
        assertFalse(isConnectedGamepad(false, true, false, true, 4, true))
        assertFalse(isConnectedGamepad(true, true, true, true, 4, true))
        assertFalse(isConnectedGamepad(true, false, false, true, 4, true))
    }

    @Test fun sourceFlagOrMotionAloneDoesNotHideTheOverlay() {
        assertFalse(isConnectedGamepad(true, true, false, true, 0, false))
        assertFalse(isConnectedGamepad(true, true, false, true, 0, true))
        assertFalse(isConnectedGamepad(true, true, false, true, 1, false))
        assertFalse(isConnectedGamepad(true, true, false, false, 4, true))
    }

    @Test fun externalDigitalAndAnalogControllersHideTheOverlay() {
        assertTrue(isConnectedGamepad(true, true, false, true, 4, false))
        assertTrue(isConnectedGamepad(true, true, false, true, 1, true))
    }
}
