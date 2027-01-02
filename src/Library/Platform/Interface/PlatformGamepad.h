#pragma once

#include <string>
#include <memory>

#include "Library/Platform/Interface/PlatformEnums.h"

class PlatformGamepad {
 public:
    virtual ~PlatformGamepad() = default;

    // TODO(captainurist): add rumble methods here!

    /**
     * @return                          Model of this gamepad.
     */
    virtual std::string model() const = 0;

    /**
     * @return                          Serial number of this gamepad.
     */
    virtual std::string serial() const = 0;

    /**
     * @return                          Type of this gamepad.
     */
    virtual PlatformGamepadType type() const = 0;

    /**
     * Returns the printed label of a positional gamepad button on this gamepad.
     *
     * @param button                    Positional button key, e.g. `KEY_GAMEPAD_A`.
     * @return                          Printed label of the button, or `GAMEPAD_LABEL_UNKNOWN` if not available.
     */
    virtual PlatformGamepadButtonLabel buttonLabel(PlatformKey button) const = 0;
};
