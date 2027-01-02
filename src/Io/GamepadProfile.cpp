#include "GamepadProfile.h"

#include "Utility/String/Format.h"

GamepadProfile::GamepadProfile(PlatformGamepadType type): _type(type) {}

bool GamepadProfile::isSwitchPro() const {
    return _type == PlatformGamepadType::GAMEPAD_TYPE_SWITCH_PRO;
}

std::string GamepadProfile::name() const {
    return isSwitchPro() ? "Switch Pro" : "Generic";
}

PlatformKey GamepadProfile::keyForButton(GamepadButton button) const {
    bool switchPro = isSwitchPro();
    switch (button) {
    case GAMEPAD_BUTTON_A:          return switchPro ? PlatformKey::KEY_GAMEPAD_B : PlatformKey::KEY_GAMEPAD_A;
    case GAMEPAD_BUTTON_B:          return switchPro ? PlatformKey::KEY_GAMEPAD_A : PlatformKey::KEY_GAMEPAD_B;
    case GAMEPAD_BUTTON_X:          return switchPro ? PlatformKey::KEY_GAMEPAD_Y : PlatformKey::KEY_GAMEPAD_X;
    case GAMEPAD_BUTTON_Y:          return switchPro ? PlatformKey::KEY_GAMEPAD_X : PlatformKey::KEY_GAMEPAD_Y;
    case GAMEPAD_BUTTON_L:          return PlatformKey::KEY_GAMEPAD_L1;
    case GAMEPAD_BUTTON_R:          return PlatformKey::KEY_GAMEPAD_R1;
    case GAMEPAD_BUTTON_ZL:         return PlatformKey::KEY_GAMEPAD_L2;
    case GAMEPAD_BUTTON_ZR:         return PlatformKey::KEY_GAMEPAD_R2;
    case GAMEPAD_BUTTON_L3:         return PlatformKey::KEY_GAMEPAD_L3;
    case GAMEPAD_BUTTON_R3:         return PlatformKey::KEY_GAMEPAD_R3;
    case GAMEPAD_BUTTON_BACK:       return PlatformKey::KEY_GAMEPAD_BACK;
    case GAMEPAD_BUTTON_START:      return PlatformKey::KEY_GAMEPAD_START;
    case GAMEPAD_BUTTON_DPAD_UP:    return PlatformKey::KEY_GAMEPAD_UP;
    case GAMEPAD_BUTTON_DPAD_DOWN:  return PlatformKey::KEY_GAMEPAD_DOWN;
    case GAMEPAD_BUTTON_DPAD_LEFT:  return PlatformKey::KEY_GAMEPAD_LEFT;
    case GAMEPAD_BUTTON_DPAD_RIGHT: return PlatformKey::KEY_GAMEPAD_RIGHT;
    default:                        return PlatformKey::KEY_NONE;
    }
}

std::optional<GamepadButton> GamepadProfile::buttonForKey(PlatformKey key) const {
    for (GamepadButton button : {GAMEPAD_BUTTON_A, GAMEPAD_BUTTON_B, GAMEPAD_BUTTON_X, GAMEPAD_BUTTON_Y,
                                 GAMEPAD_BUTTON_L, GAMEPAD_BUTTON_R, GAMEPAD_BUTTON_ZL, GAMEPAD_BUTTON_ZR,
                                 GAMEPAD_BUTTON_L3, GAMEPAD_BUTTON_R3, GAMEPAD_BUTTON_BACK, GAMEPAD_BUTTON_START,
                                 GAMEPAD_BUTTON_DPAD_UP, GAMEPAD_BUTTON_DPAD_DOWN, GAMEPAD_BUTTON_DPAD_LEFT,
                                 GAMEPAD_BUTTON_DPAD_RIGHT}) {
        if (keyForButton(button) == key)
            return button;
    }
    return std::nullopt;
}

std::string GamepadProfile::label(GamepadButton button) const {
    if (isSwitchPro()) {
        switch (button) {
        case GAMEPAD_BUTTON_A:          return "A";
        case GAMEPAD_BUTTON_B:          return "B";
        case GAMEPAD_BUTTON_X:          return "X";
        case GAMEPAD_BUTTON_Y:          return "Y";
        case GAMEPAD_BUTTON_L:          return "L";
        case GAMEPAD_BUTTON_R:          return "R";
        case GAMEPAD_BUTTON_ZL:         return "ZL";
        case GAMEPAD_BUTTON_ZR:         return "ZR";
        case GAMEPAD_BUTTON_L3:         return "L3";
        case GAMEPAD_BUTTON_R3:         return "R3";
        case GAMEPAD_BUTTON_BACK:       return "-";
        case GAMEPAD_BUTTON_START:      return "+";
        case GAMEPAD_BUTTON_DPAD_UP:    return "D-pad Up";
        case GAMEPAD_BUTTON_DPAD_DOWN:  return "D-pad Down";
        case GAMEPAD_BUTTON_DPAD_LEFT:  return "D-pad Left";
        case GAMEPAD_BUTTON_DPAD_RIGHT: return "D-pad Right";
        default:                        return "";
        }
    }

    switch (button) {
    case GAMEPAD_BUTTON_A:          return "A";
    case GAMEPAD_BUTTON_B:          return "B";
    case GAMEPAD_BUTTON_X:          return "X";
    case GAMEPAD_BUTTON_Y:          return "Y";
    case GAMEPAD_BUTTON_L:          return "L1";
    case GAMEPAD_BUTTON_R:          return "R1";
    case GAMEPAD_BUTTON_ZL:         return "L2";
    case GAMEPAD_BUTTON_ZR:         return "R2";
    case GAMEPAD_BUTTON_L3:         return "L3";
    case GAMEPAD_BUTTON_R3:         return "R3";
    case GAMEPAD_BUTTON_BACK:       return "Back";
    case GAMEPAD_BUTTON_START:      return "Start";
    case GAMEPAD_BUTTON_DPAD_UP:    return "D-pad Up";
    case GAMEPAD_BUTTON_DPAD_DOWN:  return "D-pad Down";
    case GAMEPAD_BUTTON_DPAD_LEFT:  return "D-pad Left";
    case GAMEPAD_BUTTON_DPAD_RIGHT: return "D-pad Right";
    default:                        return "";
    }
}

std::string GamepadProfile::labelForKey(PlatformKey key) const {
    std::optional<GamepadButton> button = buttonForKey(key);
    return button ? label(*button) : "";
}

static const char *keyName(PlatformKey key) {
    switch (key) {
    case PlatformKey::KEY_GAMEPAD_A:    return "KEY_GAMEPAD_A";
    case PlatformKey::KEY_GAMEPAD_B:    return "KEY_GAMEPAD_B";
    case PlatformKey::KEY_GAMEPAD_X:    return "KEY_GAMEPAD_X";
    case PlatformKey::KEY_GAMEPAD_Y:    return "KEY_GAMEPAD_Y";
    case PlatformKey::KEY_GAMEPAD_LEFT:  return "KEY_GAMEPAD_LEFT";
    case PlatformKey::KEY_GAMEPAD_RIGHT: return "KEY_GAMEPAD_RIGHT";
    case PlatformKey::KEY_GAMEPAD_UP:    return "KEY_GAMEPAD_UP";
    case PlatformKey::KEY_GAMEPAD_DOWN:  return "KEY_GAMEPAD_DOWN";
    case PlatformKey::KEY_GAMEPAD_L1:    return "KEY_GAMEPAD_L1";
    case PlatformKey::KEY_GAMEPAD_R1:    return "KEY_GAMEPAD_R1";
    case PlatformKey::KEY_GAMEPAD_L2:    return "KEY_GAMEPAD_L2";
    case PlatformKey::KEY_GAMEPAD_R2:    return "KEY_GAMEPAD_R2";
    case PlatformKey::KEY_GAMEPAD_L3:    return "KEY_GAMEPAD_L3";
    case PlatformKey::KEY_GAMEPAD_R3:    return "KEY_GAMEPAD_R3";
    case PlatformKey::KEY_GAMEPAD_START: return "KEY_GAMEPAD_START";
    case PlatformKey::KEY_GAMEPAD_BACK:  return "KEY_GAMEPAD_BACK";
    default:                            return "KEY_NONE";
    }
}

std::string GamepadProfile::describeButtonMap() const {
    std::string result;
    for (GamepadButton button : {GAMEPAD_BUTTON_A, GAMEPAD_BUTTON_B, GAMEPAD_BUTTON_X, GAMEPAD_BUTTON_Y,
                                 GAMEPAD_BUTTON_L, GAMEPAD_BUTTON_R, GAMEPAD_BUTTON_ZL, GAMEPAD_BUTTON_ZR,
                                 GAMEPAD_BUTTON_L3, GAMEPAD_BUTTON_R3, GAMEPAD_BUTTON_BACK, GAMEPAD_BUTTON_START,
                                 GAMEPAD_BUTTON_DPAD_UP, GAMEPAD_BUTTON_DPAD_DOWN, GAMEPAD_BUTTON_DPAD_LEFT,
                                 GAMEPAD_BUTTON_DPAD_RIGHT}) {
        if (!result.empty())
            result += ", ";
        result += fmt::format("{}={}", label(button), keyName(keyForButton(button)));
    }
    return result;
}

std::string GamepadProfile::typeName(PlatformGamepadType type) {
    switch (type) {
    case PlatformGamepadType::GAMEPAD_TYPE_STANDARD:             return "Standard";
    case PlatformGamepadType::GAMEPAD_TYPE_XBOX360:              return "Xbox 360";
    case PlatformGamepadType::GAMEPAD_TYPE_XBOXONE:              return "Xbox One";
    case PlatformGamepadType::GAMEPAD_TYPE_PS3:                  return "PlayStation 3";
    case PlatformGamepadType::GAMEPAD_TYPE_PS4:                  return "PlayStation 4";
    case PlatformGamepadType::GAMEPAD_TYPE_PS5:                  return "PlayStation 5";
    case PlatformGamepadType::GAMEPAD_TYPE_SWITCH_PRO:           return "Nintendo Switch Pro";
    case PlatformGamepadType::GAMEPAD_TYPE_SWITCH_JOYCON_LEFT:   return "Nintendo Switch Joy-Con Left";
    case PlatformGamepadType::GAMEPAD_TYPE_SWITCH_JOYCON_RIGHT:  return "Nintendo Switch Joy-Con Right";
    case PlatformGamepadType::GAMEPAD_TYPE_SWITCH_JOYCON_PAIR:   return "Nintendo Switch Joy-Con Pair";
    default:                                                     return "Unknown";
    }
}
