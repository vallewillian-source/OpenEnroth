#pragma once

#include "Utility/IndexedArray.h"

#include "Library/Platform/Filters/PlatformEventFilter.h"
#include "Library/Platform/Proxy/ProxyEventLoop.h"

class PlatformGamepad;

// TODO(captainurist): Merge into KeyboardController, and share the mapping from sticks to keys with
//                     GameWindowHandler::gamepadAxisEvent.
class GamepadController: public PlatformEventFilter, public ProxyEventLoop {
 public:
    GamepadController();

    [[nodiscard]] bool isKeyPressedThisFrame(PlatformKey key) const;
    [[nodiscard]] bool isKeyReleasedThisFrame(PlatformKey key) const;
    [[nodiscard]] bool isKeyDownThisFrame(PlatformKey key) const;
    [[nodiscard]] float leftStickX() const { return _leftStickX; }
    [[nodiscard]] float leftStickY() const { return _leftStickY; }
    [[nodiscard]] float rightStickX() const { return _rightStickX; }
    [[nodiscard]] float rightStickY() const { return _rightStickY; }
    [[nodiscard]] float leftTrigger() const { return _leftTrigger; }
    [[nodiscard]] float rightTrigger() const { return _rightTrigger; }
    [[nodiscard]] bool isConnected() const { return _connected; }
    [[nodiscard]] const PlatformGamepad *activeGamepad() const { return _activeGamepad; }

    void reset();

 private:
    virtual bool activationEvent(const PlatformWindowEvent *event) override;
    virtual bool gamepadConnectionEvent(const PlatformGamepadEvent *event) override;
    virtual bool gamepadKeyPressEvent(const PlatformGamepadKeyEvent *event) override;
    virtual bool gamepadKeyReleaseEvent(const PlatformGamepadKeyEvent *event) override;
    virtual bool gamepadAxisEvent(const PlatformGamepadAxisEvent *event) override;
    virtual void processMessages(PlatformEventHandler *eventHandler) override;

    void keyPress(PlatformKey key);
    void keyRelease(PlatformKey key);
    void trackActiveGamepad(const PlatformGamepad *gamepad);

 private:
    /** Whether the gamepad key is currently held down. */
    IndexedArray<bool, PlatformKey::KEY_FIRST, PlatformKey::KEY_LAST> _isKeyDown = {{}};

    /** Whether the gamepad key was pressed this frame. */
    IndexedArray<bool, PlatformKey::KEY_FIRST, PlatformKey::KEY_LAST> _isKeyPressedThisFrame = {{}};

    /** Whether the gamepad key was released this frame. */
    IndexedArray<bool, PlatformKey::KEY_FIRST, PlatformKey::KEY_LAST> _isKeyReleasedThisFrame = {{}};

    /** Raw stick values in [-1, 1]. Vertical axes grow downwards. */
    float _leftStickX = 0.0f;
    float _leftStickY = 0.0f;
    float _rightStickX = 0.0f;
    float _rightStickY = 0.0f;

    /** Raw trigger values in [0, 1]. */
    float _leftTrigger = 0.0f;
    float _rightTrigger = 0.0f;

    bool _connected = false;
    const PlatformGamepad *_activeGamepad = nullptr;
};
