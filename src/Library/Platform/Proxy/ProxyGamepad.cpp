#include "ProxyGamepad.h"

#include <string>

ProxyGamepad::ProxyGamepad(PlatformGamepad *base): ProxyBase<PlatformGamepad>(base) {}

std::string ProxyGamepad::model() const {
    return nonNullBase()->model();
}

std::string ProxyGamepad::serial() const {
    return nonNullBase()->serial();
}

PlatformGamepadType ProxyGamepad::type() const {
    return nonNullBase()->type();
}

PlatformGamepadButtonLabel ProxyGamepad::buttonLabel(PlatformKey button) const {
    return nonNullBase()->buttonLabel(button);
}
