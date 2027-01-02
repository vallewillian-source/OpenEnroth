#include "GamepadInputRouter.h"

#include <utility>

#include "Application/GameConfig.h"

#include "Arcomage/Arcomage.h"

#include "Engine/Engine.h"

#include "GUI/GUIMessageQueue.h"
#include "GUI/GUIWindow.h"

#include "Io/KeyboardInputHandler.h"

#include "Library/Logger/Logger.h"
#include "Library/Platform/Interface/PlatformEvents.h"
#include "Library/Platform/Interface/PlatformGamepad.h"

extern InputAction currently_selected_action_for_binding; // 506E68

std::shared_ptr<GamepadInputRouter> gamepadInputRouter = nullptr;

GamepadInputRouter::GamepadInputRouter(std::shared_ptr<GameConfig> config): _config(std::move(config)) {}

bool GamepadInputRouter::isModernMode() const {
    return _config && _config->controller.ModernNavigation.value();
}

void GamepadInputRouter::onGamepadConnection(const PlatformGamepadEvent *event) {
    if (!isModernMode() || !event)
        return;

    if (event->type == EVENT_GAMEPAD_CONNECTED) {
        trackGamepad(event->gamepad, true);
    } else if (event->type == EVENT_GAMEPAD_DISCONNECTED) {
        if (event->gamepad && event->gamepad != _activeGamepad)
            return;
        if (event->gamepad)
            logDisconnected(event->gamepad);
        _activeGamepad = nullptr;
        _connected = false;
        _mappingLogged = false;
        _profile = GamepadProfile();
        resetButtonState();
        _context = detectContext();
    }
}

void GamepadInputRouter::onGamepadKeyPress(const PlatformGamepadKeyEvent *event) {
    if (!isModernMode() || !event)
        return;

    trackGamepad(event->gamepad, true);
    syncContext();
    if (_context != GAMEPAD_CONTEXT_GAMEPLAY && _context != GAMEPAD_CONTEXT_UI)
        return;

    std::optional<GamepadButton> button = _profile.buttonForKey(event->key);
    if (button)
        handleButtonPress(*button);
}

void GamepadInputRouter::onGamepadKeyRelease(const PlatformGamepadKeyEvent *event) {
    if (!isModernMode() || !event)
        return;

    trackGamepad(event->gamepad, false);
    syncContext();
    if (_context != GAMEPAD_CONTEXT_GAMEPLAY && _context != GAMEPAD_CONTEXT_UI) {
        resetButtonState();
        return;
    }

    std::optional<GamepadButton> button = _profile.buttonForKey(event->key);
    if (button)
        handleButtonRelease(*button);
}

void GamepadInputRouter::onGamepadAxis(const PlatformGamepadAxisEvent *event) {
    if (!isModernMode() || !event)
        return;
    if (event->axis != PlatformKey::KEY_GAMEPAD_L2 && event->axis != PlatformKey::KEY_GAMEPAD_R2)
        return;

    trackGamepad(event->gamepad, true);
    syncContext();
    if (_context != GAMEPAD_CONTEXT_GAMEPLAY && _context != GAMEPAD_CONTEXT_UI)
        return;

    GamepadButton button = event->axis == PlatformKey::KEY_GAMEPAD_L2 ? GAMEPAD_BUTTON_ZL : GAMEPAD_BUTTON_ZR;
    if (event->value >= 0.5f) {
        handleButtonPress(button);
    } else {
        handleButtonRelease(button);
    }
}

bool GamepadInputRouter::isActionPressedThisFrame(InputAction action) const {
    if (_context != GAMEPAD_CONTEXT_GAMEPLAY)
        return false;

    switch (action) {
    case INPUT_ACTION_INTERACT:         return _isButtonPressedThisFrame[GAMEPAD_BUTTON_A];
    case INPUT_ACTION_JUMP:             return _isButtonPressedThisFrame[GAMEPAD_BUTTON_X];
    case INPUT_ACTION_OPEN_SPELLBOOK:   return _isButtonPressedThisFrame[GAMEPAD_BUTTON_Y];
    case INPUT_ACTION_ATTACK:           return _isButtonPressedThisFrame[GAMEPAD_BUTTON_ZR];
    case INPUT_ACTION_QUICK_CAST:       return _isButtonPressedThisFrame[GAMEPAD_BUTTON_ZL];
    case INPUT_ACTION_TOGGLE_ALWAYS_RUN: return _isButtonPressedThisFrame[GAMEPAD_BUTTON_L3];
    case INPUT_ACTION_CENTER_VIEW:      return _isButtonPressedThisFrame[GAMEPAD_BUTTON_R3];
    case INPUT_ACTION_NEXT_CHAR:
        return _isButtonPressedThisFrame[GAMEPAD_BUTTON_DPAD_RIGHT] || _isButtonPressedThisFrame[GAMEPAD_BUTTON_DPAD_LEFT];
    case INPUT_ACTION_TOGGLE_TURN_BASED: return _isButtonPressedThisFrame[GAMEPAD_BUTTON_DPAD_UP];
    case INPUT_ACTION_REST:             return _isButtonPressedThisFrame[GAMEPAD_BUTTON_DPAD_DOWN];
    default:                            return false;
    }
}

bool GamepadInputRouter::isActionDownThisFrame(InputAction action) const {
    if (_context != GAMEPAD_CONTEXT_GAMEPLAY)
        return false;

    switch (action) {
    case INPUT_ACTION_INTERACT:         return isButtonDownThisFrame(GAMEPAD_BUTTON_A);
    case INPUT_ACTION_JUMP:             return isButtonDownThisFrame(GAMEPAD_BUTTON_X);
    case INPUT_ACTION_OPEN_SPELLBOOK:   return isButtonDownThisFrame(GAMEPAD_BUTTON_Y);
    case INPUT_ACTION_ATTACK:           return isButtonDownThisFrame(GAMEPAD_BUTTON_ZR);
    case INPUT_ACTION_QUICK_CAST:       return isButtonDownThisFrame(GAMEPAD_BUTTON_ZL);
    case INPUT_ACTION_TOGGLE_ALWAYS_RUN: return isButtonDownThisFrame(GAMEPAD_BUTTON_L3);
    case INPUT_ACTION_CENTER_VIEW:      return isButtonDownThisFrame(GAMEPAD_BUTTON_R3);
    case INPUT_ACTION_NEXT_CHAR:
        return isButtonDownThisFrame(GAMEPAD_BUTTON_DPAD_RIGHT) || isButtonDownThisFrame(GAMEPAD_BUTTON_DPAD_LEFT);
    case INPUT_ACTION_TOGGLE_TURN_BASED: return isButtonDownThisFrame(GAMEPAD_BUTTON_DPAD_UP);
    case INPUT_ACTION_REST:             return isButtonDownThisFrame(GAMEPAD_BUTTON_DPAD_DOWN);
    default:                            return false;
    }
}

bool GamepadInputRouter::isReverseCycleDownThisFrame() const {
    if (_context != GAMEPAD_CONTEXT_GAMEPLAY)
        return false;
    return isButtonDownThisFrame(GAMEPAD_BUTTON_DPAD_LEFT) && !isButtonDownThisFrame(GAMEPAD_BUTTON_DPAD_RIGHT);
}

void GamepadInputRouter::setReverseCycleLatched(bool latched) {
    _reverseCycleLatched = latched;
}

bool GamepadInputRouter::consumeReverseCycleLatch() {
    return std::exchange(_reverseCycleLatched, false);
}

void GamepadInputRouter::endFrame() {
    _isButtonPressedThisFrame.fill(false);
    _isButtonReleasedThisFrame.fill(false);
}

void GamepadInputRouter::updateContext() {
    syncContext();
}

void GamepadInputRouter::reset() {
    resetButtonState();
    _context = detectContext();
}

bool GamepadInputRouter::isButtonDown(GamepadButton button) const {
    return isButtonDownThisFrame(button);
}

bool GamepadInputRouter::isButtonPressedThisFrame(GamepadButton button) const {
    return _isButtonPressedThisFrame[button];
}

bool GamepadInputRouter::isButtonReleasedThisFrame(GamepadButton button) const {
    return _isButtonReleasedThisFrame[button];
}

bool GamepadInputRouter::isButtonDownThisFrame(GamepadButton button) const {
    return _isButtonDown[button] || _isButtonPressedThisFrame[button];
}

GamepadInputContext GamepadInputRouter::detectContext() const {
    if (!isModernMode())
        return GAMEPAD_CONTEXT_INACTIVE;
    if (engine && engine->isOverlayOpen())
        return GAMEPAD_CONTEXT_INACTIVE;
    if (pArcomageGame && pArcomageGame->_gameInProgress)
        return GAMEPAD_CONTEXT_INACTIVE;
    if (currently_selected_action_for_binding != INPUT_ACTION_INVALID)
        return GAMEPAD_CONTEXT_BINDING_CAPTURE;
    if (keyboardInputHandler && keyboardInputHandler->isTextInputActive())
        return GAMEPAD_CONTEXT_TEXT_ENTRY;
    if (current_screen_type == SCREEN_GAME && GetCurrentMenuID() == MENU_NONE)
        return GAMEPAD_CONTEXT_GAMEPLAY;
    return GAMEPAD_CONTEXT_UI;
}

void GamepadInputRouter::syncContext() {
    GamepadInputContext context = detectContext();
    if (context != _context) {
        _context = context;
        resetButtonState();
    }
}

void GamepadInputRouter::resetButtonState() {
    _isButtonDown.fill(false);
    _isButtonPressedThisFrame.fill(false);
    _isButtonReleasedThisFrame.fill(false);
    _reverseCycleLatched = false;
}

void GamepadInputRouter::trackGamepad(const PlatformGamepad *gamepad, bool announce) {
    if (!gamepad)
        return;

    if (gamepad != _activeGamepad) {
        resetButtonState();
        _activeGamepad = gamepad;
        _connected = true;
        _profile = GamepadProfile(gamepad->type());
        _mappingLogged = false;
    }

    if (announce && !_mappingLogged) {
        logConnected(gamepad);
        _mappingLogged = true;
    }
}

void GamepadInputRouter::logConnected(const PlatformGamepad *gamepad) const {
    MM_INFO("Gamepad connected model='{}', serial='{}', type='{}', profile='{}', labels={}",
            gamepad->model(), gamepad->serial(), GamepadProfile::typeName(gamepad->type()), _profile.name(),
            _profile.describeButtonMap());
}

void GamepadInputRouter::logDisconnected(const PlatformGamepad *gamepad) const {
    MM_INFO("Gamepad disconnected model='{}', serial='{}', type='{}'",
            gamepad->model(), gamepad->serial(), GamepadProfile::typeName(gamepad->type()));
}

void GamepadInputRouter::handleButtonPress(GamepadButton button) {
    if (_isButtonDown[button])
        return;

    _isButtonDown[button] = true;
    _isButtonPressedThisFrame[button] = true;

    if (button == GAMEPAD_BUTTON_B || button == GAMEPAD_BUTTON_START) {
        if (engine && engine->_messageQueue)
            engine->_messageQueue->addMessageCurrentFrame(UIMSG_Escape, window_SpeakInHouse != 0, 0);
    }
}

void GamepadInputRouter::handleButtonRelease(GamepadButton button) {
    if (!_isButtonDown[button])
        return;

    _isButtonDown[button] = false;
    _isButtonReleasedThisFrame[button] = true;
}
