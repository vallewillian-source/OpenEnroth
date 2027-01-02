#pragma once

/**
 * Per-frame analog controller state written by KeyboardInputHandler.
 */
struct AnalogInput {
    /** Movement direction in camera space, normalized. x is right and y is forward. */
    float moveX = 0.0f;
    float moveY = 0.0f;

    /** Movement magnitude after the radial deadzone, in [0, 1]. */
    float moveMagnitude = 0.0f;

    bool moveActive = false;

    /** Whether controller sprint is active this frame. */
    bool sprintActive = false;

    /** Look rates in polar units per second. Positive yaw turns left and positive pitch looks up. */
    float lookYawRate = 0.0f;
    float lookPitchRate = 0.0f;
};

/**
 * Analog state for the current frame. Zero when no stick is deflected or modern navigation is disabled.
 */
extern AnalogInput currentAnalogInput;
