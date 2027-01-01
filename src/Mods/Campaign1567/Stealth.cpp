#include "Stealth.h"

#include <algorithm>
#include <ranges>

// Stealth tuning values.
static constexpr float StealthBaseNoticeReduction = 0.25f;
static constexpr float StealthNoticeReductionPerSkillLevel = 0.02f;
static constexpr float StealthMaxNoticeReduction = 0.60f;
static constexpr float StealthRunningReductionMultiplier = 0.5f;
static constexpr int StealthAttackDamagePercent = 150;
static constexpr float StealthBreakDurationSeconds = 5.0f;
static constexpr float StealthRunningSpeedFactor = 1.5f; // Relative to walking speed.
static constexpr float StealthMaxMovementSpeedFactor = 16.0f; // Faster movement is a teleport or map load.
static constexpr std::string_view StealthAttackMessage = "Ataque furtivo!";

Stealth::Stealth(const CampaignRules *rules) : _rules(rules) {}

void Stealth::update(std::span<const CampaignStealthMember> party, Vec3f partyPos, float dtSeconds, float walkSpeed) {
    _suppressedSeconds = std::max(0.0f, _suppressedSeconds - std::max(0.0f, dtSeconds));

    _hasActiveMateira = false;
    for (const CampaignStealthMember &member : party) {
        if (member.canAct && isMateira(member)) {
            _hasActiveMateira = true;
            _mateiraSkillLevel = member.skillLevel;
            break;
        }
    }

    if (!_hasLastPartyPos) {
        _lastPartyPos = partyPos;
        _hasLastPartyPos = true;
        _running = false;
        return;
    }

    Vec3f previousPos = _lastPartyPos;
    _lastPartyPos = partyPos;
    if (dtSeconds <= 0.0f || walkSpeed <= 0.0f) {
        _running = false;
        return;
    }

    float speed = (partyPos.xy() - previousPos.xy()).length() / dtSeconds;
    _running = speed > StealthRunningSpeedFactor * walkSpeed && speed <= StealthMaxMovementSpeedFactor * walkSpeed;
}

double Stealth::enemyNoticeDistance(double distance, bool alreadyNoticed) const {
    if (alreadyNoticed || !active())
        return distance;

    float reduction = std::min(StealthMaxNoticeReduction,
                               StealthBaseNoticeReduction + StealthNoticeReductionPerSkillLevel * _mateiraSkillLevel);
    if (_running)
        reduction *= StealthRunningReductionMultiplier;
    return distance * (1.0 - reduction);
}

bool Stealth::isStealthAttack(const CampaignStealthMember &attacker, bool targetAlreadyNoticed) const {
    if (targetAlreadyNoticed || !active())
        return false;
    return attacker.canAct && isMateira(attacker);
}

int Stealth::applyStealthAttackBonus(int damage) const {
    return damage * StealthAttackDamagePercent / 100;
}

std::string_view Stealth::stealthAttackMessage() const {
    return StealthAttackMessage;
}

void Stealth::breakStealth() {
    _suppressedSeconds = StealthBreakDurationSeconds;
}

bool Stealth::active() const {
    return _rules && _rules->enabled() && _hasActiveMateira && _suppressedSeconds <= 0.0f;
}

bool Stealth::isMateira(const CampaignStealthMember &member) const {
    const CampaignClassRules *rules = _rules ? _rules->classRules(member.classType) : nullptr;
    return rules && std::ranges::find(rules->fixedSkills, SKILL_CAMPAIGN_STEALTH) != rules->fixedSkills.end();
}
