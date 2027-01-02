#pragma once

#include <memory>

#include "Io/GamepadProfile.h"
#include "Io/InputEnums.h"

#include "Library/Platform/Interface/PlatformEnums.h"

#include "Utility/IndexedArray.h"

class GameConfig;
class PlatformGamepad;
class PlatformGamepadEvent;
class PlatformGamepadKeyEvent;
class PlatformGamepadAxisEvent;

/**
 * Input context that decides how controller events are routed.
 */
enum class GamepadInputContext {
    GAMEPAD_CONTEXT_INACTIVE = 0,
    GAMEPAD_CONTEXT_GAMEPLAY,
    GAMEPAD_CONTEXT_UI,
    GAMEPAD_CONTEXT_TEXT_ENTRY,
    GAMEPAD_CONTEXT_BINDING_CAPTURE,
};
using enum GamepadInputContext;

/**
 * Routes modern gamepad events by context and resolves base gameplay buttons through the device profile.
 */
class GamepadInputRouter {
 public:
    explicit GamepadInputRouter(std::shared_ptr<GameConfig> config);

    void onGamepadConnection(const PlatformGamepadEvent *event);
    void onGamepadKeyPress(const PlatformGamepadKeyEvent *event);
    void onGamepadKeyRelease(const PlatformGamepadKeyEvent *event);
    void onGamepadAxis(const PlatformGamepadAxisEvent *event);

    /**
     * @param action                    Gameplay action to query.
     * @return                          Whether the mapped controller button was pressed this frame.
     */
    [[nodiscard]] bool isActionPressedThisFrame(InputAction action) const;

    /**
     * @param action                    Gameplay action to query.
     * @return                          Whether the mapped controller button is held this frame.
     */
    [[nodiscard]] bool isActionDownThisFrame(InputAction action) const;

    /**
     * @return                          Whether the character cycle button for the previous character is held.
     */
    [[nodiscard]] bool isReverseCycleDownThisFrame() const;

    /**
     * @return                          Whether the sprint button was pressed this frame in gameplay.
     */
    [[nodiscard]] bool isSprintPressedThisFrame() const;

    void setReverseCycleLatched(bool latched);
    [[nodiscard]] bool consumeReverseCycleLatch();

    void endFrame();
    void updateContext();
    void reset();

    [[nodiscard]] GamepadInputContext context() const { return _context; }
    [[nodiscard]] const GamepadProfile &profile() const { return _profile; }
    [[nodiscard]] bool isModernMode() const;
    [[nodiscard]] bool isButtonDown(GamepadButton button) const;
    [[nodiscard]] bool isButtonPressedThisFrame(GamepadButton button) const;
    [[nodiscard]] bool isButtonReleasedThisFrame(GamepadButton button) const;

 private:
    [[nodiscard]] bool isButtonDownThisFrame(GamepadButton button) const;
    [[nodiscard]] GamepadInputContext detectContext() const;
    void syncContext();
    void resetButtonState();
    void trackGamepad(const PlatformGamepad *gamepad, bool announce);
    void logConnected(const PlatformGamepad *gamepad) const;
    void logDisconnected(const PlatformGamepad *gamepad) const;
    void handleButtonPress(GamepadButton button);
    void handleButtonRelease(GamepadButton button);

 private:
    std::shared_ptr<GameConfig> _config;
    GamepadProfile _profile;
    const PlatformGamepad *_activeGamepad = nullptr;
    bool _connected = false;
    bool _mappingLogged = false;
    bool _reverseCycleLatched = false;
    GamepadInputContext _context = GAMEPAD_CONTEXT_INACTIVE;

    IndexedArray<bool, GAMEPAD_BUTTON_FIRST, GAMEPAD_BUTTON_LAST> _isButtonDown = {{}};
    IndexedArray<bool, GAMEPAD_BUTTON_FIRST, GAMEPAD_BUTTON_LAST> _isButtonPressedThisFrame = {{}};
    IndexedArray<bool, GAMEPAD_BUTTON_FIRST, GAMEPAD_BUTTON_LAST> _isButtonReleasedThisFrame = {{}};
};

extern std::shared_ptr<GamepadInputRouter> gamepadInputRouter;
