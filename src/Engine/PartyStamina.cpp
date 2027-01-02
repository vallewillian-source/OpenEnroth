#include "PartyStamina.h"

#include <algorithm>
#include <cmath>

#include "Application/GameConfig.h"

#include "Engine/Engine.h"
#include "Engine/Party.h"

PartyStamina partyStamina;

float PartyStamina::computeMaximum() const {
    if (!engine || !engine->config || !pParty || pParty->pCharacters.size() <= 0)
        return 0.0f;

    float totalEndurance = 0.0f;
    for (const Character &character : pParty->pCharacters)
        totalEndurance += character.GetActualEndurance();
    float averageEndurance = totalEndurance / pParty->pCharacters.size();
    float maximum = engine->config->controller.StaminaBaseSeconds.value() +
        averageEndurance * engine->config->controller.StaminaPerEndurance.value();
    return std::max(maximum, 0.0f);
}

void PartyStamina::refreshMaximum() {
    float maximum = computeMaximum();
    if (maximum <= 0.0f) {
        _maximum = 0.0f;
        _current = 0.0f;
        return;
    }

    if (_maximum <= 0.0f) {
        _maximum = maximum;
        _current = maximum;
    } else if (maximum != _maximum) {
        float fraction = _current / _maximum;
        _maximum = maximum;
        _current = std::clamp(fraction * _maximum, 0.0f, _maximum);
    }
    _current = std::min(_current, _maximum);
}

void PartyStamina::reset() {
    _maximum = computeMaximum();
    _current = _maximum;
    _recoveryDelayRemaining = 0.0f;
    _exhausted = false;
}

void PartyStamina::update(bool sprinting, bool moving, bool turnBased, float dtSeconds) {
    if (dtSeconds <= 0.0f || !engine || !engine->config)
        return;
    refreshMaximum();
    if (_maximum <= 0.0f)
        return;
    if (turnBased)
        return;

    if (sprinting && moving && _current > 0.0f) {
        _current = std::max(0.0f, _current - engine->config->controller.StaminaDrainPerSecond.value() * dtSeconds);
        _recoveryDelayRemaining = engine->config->controller.StaminaRecoveryDelaySeconds.value();
        if (_current <= 0.0f) {
            _current = 0.0f;
            _exhausted = true;
        }
        return;
    }

    if (_recoveryDelayRemaining > 0.0f) {
        _recoveryDelayRemaining = std::max(0.0f, _recoveryDelayRemaining - dtSeconds);
        if (_recoveryDelayRemaining > 0.0f)
            return;
    }

    float recoveryRate = moving ? engine->config->controller.StaminaRecoveryWalk.value() :
                                  engine->config->controller.StaminaRecoveryIdle.value();
    _current = std::min(_maximum, _current + std::max(recoveryRate, 0.0f) * dtSeconds);
    if (_exhausted && _current >= _maximum * engine->config->controller.StaminaResumeFraction.value())
        _exhausted = false;
}

float PartyStamina::fraction() const {
    if (_maximum <= 0.0f)
        return 1.0f;
    return std::clamp(_current / _maximum, 0.0f, 1.0f);
}

bool PartyStamina::canSprint() const {
    return _maximum > 0.0f && _current > 0.0f && !_exhausted;
}
