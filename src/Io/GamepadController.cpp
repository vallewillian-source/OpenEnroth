#include "GamepadController.h"

#include <algorithm>

#include "Library/Platform/Interface/PlatformEvents.h"

GamepadController::GamepadController() : PlatformEventFilter({
    EVENT_GAMEPAD_KEY_PRESS,
    EVENT_GAMEPAD_KEY_RELEASE,
    EVENT_GAMEPAD_AXIS,
    EVENT_GAMEPAD_CONNECTED,
    EVENT_GAMEPAD_DISCONNECTED,
    EVENT_WINDOW_DEACTIVATE
}) {}

bool GamepadController::isKeyPressedThisFrame(PlatformKey key) const {
    if (key == PlatformKey::KEY_NONE)
        return false;

    return _isKeyPressedThisFrame[key];
}

bool GamepadController::isKeyReleasedThisFrame(PlatformKey key) const {
    if (key == PlatformKey::KEY_NONE)
        return false;

    return _isKeyReleasedThisFrame[key];
}

bool GamepadController::isKeyDownThisFrame(PlatformKey key) const {
    if (key == PlatformKey::KEY_NONE)
        return false;

    return _isKeyDown[key] || _isKeyPressedThisFrame[key];
}

bool GamepadController::activationEvent(const PlatformWindowEvent *event) {
    if (event->type == EVENT_WINDOW_DEACTIVATE)
        reset();
    return false;
}

bool GamepadController::gamepadConnectionEvent(const PlatformGamepadEvent *event) {
    if (event->type == EVENT_GAMEPAD_CONNECTED) {
        if (_activeGamepad == nullptr)
            trackActiveGamepad(event->gamepad);
    } else if (event->type == EVENT_GAMEPAD_DISCONNECTED) {
        if (event->gamepad == nullptr || event->gamepad == _activeGamepad) {
            _activeGamepad = nullptr;
            _connected = false;
            reset();
        }
    }
    return false;
}

bool GamepadController::gamepadKeyPressEvent(const PlatformGamepadKeyEvent *event) {
    trackActiveGamepad(event->gamepad);
    keyPress(event->key);
    return false;
}

bool GamepadController::gamepadKeyReleaseEvent(const PlatformGamepadKeyEvent *event) {
    trackActiveGamepad(event->gamepad);
    keyRelease(event->key);
    return false;
}

bool GamepadController::gamepadAxisEvent(const PlatformGamepadAxisEvent *event) {
    trackActiveGamepad(event->gamepad);

    PlatformKey positiveKey = event->axis;
    PlatformKey negativeKey = PlatformKey::KEY_NONE;
    switch (event->axis) {
    case PlatformKey::KEY_GAMEPAD_LEFTSTICK_RIGHT:
        _leftStickX = event->value;
        negativeKey = PlatformKey::KEY_GAMEPAD_LEFTSTICK_LEFT;
        break;
    case PlatformKey::KEY_GAMEPAD_LEFTSTICK_DOWN:
        _leftStickY = event->value;
        negativeKey = PlatformKey::KEY_GAMEPAD_LEFTSTICK_UP;
        break;
    case PlatformKey::KEY_GAMEPAD_RIGHTSTICK_RIGHT:
        _rightStickX = event->value;
        negativeKey = PlatformKey::KEY_GAMEPAD_RIGHTSTICK_LEFT;
        break;
    case PlatformKey::KEY_GAMEPAD_RIGHTSTICK_DOWN:
        _rightStickY = event->value;
        negativeKey = PlatformKey::KEY_GAMEPAD_RIGHTSTICK_UP;
        break;
    case PlatformKey::KEY_GAMEPAD_L2:
        _leftTrigger = std::clamp(event->value, 0.0f, 1.0f);
        if (event->value >= 0.5f) {
            keyPress(positiveKey);
        } else {
            keyRelease(positiveKey);
        }
        return false;
    case PlatformKey::KEY_GAMEPAD_R2:
        _rightTrigger = std::clamp(event->value, 0.0f, 1.0f);
        if (event->value >= 0.5f) {
            keyPress(positiveKey);
        } else {
            keyRelease(positiveKey);
        }
        return false;
    default:
        return false;
    }

    if (event->value >= 0.5f) {
        keyRelease(negativeKey);
        keyPress(positiveKey);
    } else if (event->value <= -0.5f) {
        keyRelease(positiveKey);
        keyPress(negativeKey);
    } else {
        keyRelease(positiveKey);
        keyRelease(negativeKey);
    }
    return false;
}

void GamepadController::keyPress(PlatformKey key) {
    if (key == PlatformKey::KEY_NONE || _isKeyDown[key])
        return;

    _isKeyDown[key] = true;
    _isKeyPressedThisFrame[key] = true;
}

void GamepadController::keyRelease(PlatformKey key) {
    if (key == PlatformKey::KEY_NONE || !_isKeyDown[key])
        return;

    _isKeyDown[key] = false;
    _isKeyReleasedThisFrame[key] = true;
}

void GamepadController::trackActiveGamepad(const PlatformGamepad *gamepad) {
    if (!gamepad)
        return;

    _activeGamepad = gamepad;
    _connected = true;
}

void GamepadController::processMessages(PlatformEventHandler *eventHandler) {
    _isKeyPressedThisFrame.fill(false);
    _isKeyReleasedThisFrame.fill(false);
    ProxyEventLoop::processMessages(eventHandler);
}

void GamepadController::reset() {
    _isKeyDown.fill(false);
    _isKeyPressedThisFrame.fill(false);
    _isKeyReleasedThisFrame.fill(false);
    _leftStickX = 0.0f;
    _leftStickY = 0.0f;
    _rightStickX = 0.0f;
    _rightStickY = 0.0f;
    _leftTrigger = 0.0f;
    _rightTrigger = 0.0f;
}
