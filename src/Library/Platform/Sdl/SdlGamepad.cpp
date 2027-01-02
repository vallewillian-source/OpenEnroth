#include "SdlGamepad.h"

#include <cassert>
#include <string>

#include "SdlPlatformSharedState.h"
#include "SdlEnumTranslation.h"

SdlGamepad::SdlGamepad(SdlPlatformSharedState *state, SDL_Gamepad *gamepad, SDL_JoystickID id): _state(state), _gamepad(gamepad), _id(id) {
    assert(state);
    assert(gamepad);
}

SdlGamepad::~SdlGamepad() {
    SDL_CloseGamepad(_gamepad);
}

std::string SdlGamepad::model() const {
    const char *model = SDL_GetGamepadName(_gamepad);
    if (model != NULL)
        return model;

    return {};
}

std::string SdlGamepad::serial() const {
    const char *serial = SDL_GetGamepadSerial(_gamepad);
    if (serial != NULL)
        return serial;
    return {};
}

PlatformGamepadType SdlGamepad::type() const {
    return translateSdlGamepadType(SDL_GetGamepadType(_gamepad));
}

PlatformGamepadButtonLabel SdlGamepad::buttonLabel(PlatformKey button) const {
    SDL_GamepadButton sdlButton = translatePlatformGamepadButton(button);
    if (sdlButton == SDL_GAMEPAD_BUTTON_INVALID)
        return PlatformGamepadButtonLabel::GAMEPAD_LABEL_UNKNOWN;

    return translateSdlGamepadButtonLabel(SDL_GetGamepadButtonLabelForType(SDL_GetGamepadType(_gamepad), sdlButton));
}
