#pragma once

#include <memory>
#include <string>
#include <utility>

#include "Io/AnalogInput.h"
#include "Io/KeyboardController.h"
#include "Io/GamepadController.h"
#include "Io/KeyboardActionMapping.h"

#include "Core/Time/Duration.h"

#include "Library/Platform/Interface/PlatformEnums.h"

#include "Utility/IndexedArray.h"

class GameConfig;
class GUIWindow;

enum class WindowInputStatus : int32_t {
    WINDOW_INPUT_NONE = 0,
    WINDOW_INPUT_IN_PROGRESS = 1,
    WINDOW_INPUT_CONFIRMED = 2,
};
using enum WindowInputStatus;

namespace Io {
    // TODO(pskelton): Move action mapping and keyboard/gamepad state polling into a dedicated input-action dispatcher?
    // Maps keyboard and joystick controller state to game actions using KeyboardActionMapping.
class KeyboardInputHandler {
 public:
    KeyboardInputHandler(KeyboardController *keyboardController, GamepadController *gamepadController,
                         std::shared_ptr<KeyboardActionMapping> actionMapping, std::shared_ptr<GameConfig> config) {
        this->keyboardController = keyboardController;
        this->gamepadController = gamepadController;
        this->actionMapping = actionMapping;
        _config = std::move(config);

        lastKeyPressed = PlatformKey::KEY_NONE;
        inputType = TEXT_INPUT_NONE;
        window = nullptr;
    }

    bool IsRunKeyToggled() const;
    bool IsTurnStrafingToggled() const;
    bool IsStealingToggled() const;
    bool IsTakeAllToggled() const;
    bool IsAdventurerBackcycleToggled();
    bool IsSpellBackcycleToggled() const;
    bool IsCastOnClickToggled() const;

    void GenerateInputActions();
    void resetAnalogInput();

    inline PlatformKey LastPressedKey() const {
        return lastKeyPressed;
    }

    [[nodiscard]] bool isTextInputActive() const { return inputType != TEXT_INPUT_NONE; }

    void StartTextInput(TextInputType type, int max_string_len, GUIWindow *pWindow);
    bool ProcessTextInput(PlatformKey key, int c);
    void EndTextInput();

    /**
     * Ends text input, but only if it was started for the passed window. Windows that start text input call
     * this as they go away, so that the handler is never left pointing at a dead window.
     *
     * Passing the window matters. A window that's closing might not be the one the player is typing into, and
     * ending someone else's input session would drop the text they'd entered.
     *
     * @param window                    Window that's going away.
     */
    void EndTextInput(GUIWindow *window);

    const std::string &GetTextInput() const;
    void SetTextInput(std::string_view text);

 private:
    void SetWindowInputStatus(WindowInputStatus status);
    void GenerateActions(bool isPaused);
    void ProcessPausedAction(InputAction action);
    void ProcessGameplayAction(InputAction action, bool fromController);

    /**
     * Updates the per-frame analog state and applies analog look rotation.
     *
     * @param isPaused                  Whether the game timer is paused.
     */
    void updateAnalogInput(bool isPaused);

    KeyboardController *keyboardController = nullptr;
    GamepadController *gamepadController = nullptr;
    std::shared_ptr<KeyboardActionMapping> actionMapping;
    std::shared_ptr<GameConfig> _config;
    AnalogInput _analogInput;
    float _lookRemainderYaw = 0.0f;
    float _lookRemainderPitch = 0.0f;
    bool _sprintArmed = false;
    bool _sprintActive = false;
    bool _wasMoving = false;

    PlatformKey lastKeyPressed = PlatformKey::KEY_NONE;
    IndexedArray<Duration, INPUT_ACTION_FIRST_VALID, INPUT_ACTION_LAST_VALID> _repeatTimers;
    int max_input_string_len = 0;
    std::string pPressedKeysBuffer;
    TextInputType inputType = TEXT_INPUT_NONE;
    GUIWindow *window = nullptr;
};
} // namespace Io


bool UI_OnKeyDown(PlatformKey key);


extern std::shared_ptr<Io::KeyboardInputHandler> keyboardInputHandler;
