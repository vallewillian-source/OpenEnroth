#pragma once

#include <optional>
#include <string>

#include "Library/Platform/Interface/PlatformEnums.h"

/**
 * Logical controller button named after its printed label on the device.
 */
enum class GamepadButton {
    GAMEPAD_BUTTON_A = 0,
    GAMEPAD_BUTTON_B,
    GAMEPAD_BUTTON_X,
    GAMEPAD_BUTTON_Y,
    GAMEPAD_BUTTON_L,
    GAMEPAD_BUTTON_R,
    GAMEPAD_BUTTON_ZL,
    GAMEPAD_BUTTON_ZR,
    GAMEPAD_BUTTON_L3,
    GAMEPAD_BUTTON_R3,
    GAMEPAD_BUTTON_BACK,
    GAMEPAD_BUTTON_START,
    GAMEPAD_BUTTON_DPAD_UP,
    GAMEPAD_BUTTON_DPAD_DOWN,
    GAMEPAD_BUTTON_DPAD_LEFT,
    GAMEPAD_BUTTON_DPAD_RIGHT,

    GAMEPAD_BUTTON_FIRST = GAMEPAD_BUTTON_A,
    GAMEPAD_BUTTON_LAST = GAMEPAD_BUTTON_DPAD_RIGHT,
};
using enum GamepadButton;

/**
 * Maps between printed-label logical buttons and positional platform keys for one gamepad family.
 *
 * The Switch Pro profile resolves face buttons by their printed labels. Other gamepads use the positional
 * layout.
 */
class GamepadProfile {
 public:
    explicit GamepadProfile(PlatformGamepadType type = PlatformGamepadType::GAMEPAD_TYPE_UNKNOWN);

    [[nodiscard]] PlatformGamepadType type() const { return _type; }
    [[nodiscard]] bool isSwitchPro() const;
    [[nodiscard]] std::string name() const;

    /**
     * @param button                    Logical button named after its printed label.
     * @return                          Positional platform key that produces this button.
     */
    [[nodiscard]] PlatformKey keyForButton(GamepadButton button) const;

    /**
     * @param key                       Positional platform key.
     * @return                          Logical button for this key, or nothing if the key is not a button.
     */
    [[nodiscard]] std::optional<GamepadButton> buttonForKey(PlatformKey key) const;

    /**
     * @param button                    Logical button named after its printed label.
     * @return                          Printed label of the button.
     */
    [[nodiscard]] std::string label(GamepadButton button) const;

    /**
     * @param key                       Positional platform key.
     * @return                          Printed label of the button, or an empty string for an unmapped key.
     */
    [[nodiscard]] std::string labelForKey(PlatformKey key) const;

    /**
     * @return                          Readable list of printed labels and the platform keys they map to.
     */
    [[nodiscard]] std::string describeButtonMap() const;

    /**
     * @param type                      Platform gamepad type.
     * @return                          Human-readable name of the gamepad type.
     */
    static std::string typeName(PlatformGamepadType type);

 private:
    PlatformGamepadType _type;
};
