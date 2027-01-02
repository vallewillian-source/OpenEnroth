#pragma once

/**
 * In-memory party stamina used by controller sprint.
 *
 * Stamina is measured in seconds of sprint. Maximum stamina is derived from the average party Endurance and is not
 * stored in saves.
 */
class PartyStamina {
 public:
    void reset();
    void update(bool sprinting, bool moving, bool turnBased, float dtSeconds);

    [[nodiscard]] float current() const { return _current; }
    [[nodiscard]] float maximum() const { return _maximum; }
    [[nodiscard]] float fraction() const;
    [[nodiscard]] bool isExhausted() const { return _exhausted; }
    [[nodiscard]] bool canSprint() const;

 private:
    [[nodiscard]] float computeMaximum() const;
    void refreshMaximum();

 private:
    float _current = 0.0f;
    float _maximum = 0.0f;
    float _recoveryDelayRemaining = 0.0f;
    bool _exhausted = false;
};

extern PartyStamina partyStamina;
