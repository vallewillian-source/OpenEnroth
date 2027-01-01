#pragma once

#include <span>
#include <string_view>

#include "Engine/ModHooks/CampaignRules.h"

#include "Library/Geometry/Vec.h"

/**
 * Stealth rules of the 1567 campaign.
 *
 * A living Mateira hides the party, shortening the distance at which enemies notice it. Enemies that already noticed
 * the party keep the MM7 distances. The first hit of the Mateira against an enemy that has not noticed the party is
 * a stealth attack. Attacking or taking damage breaks stealth for a while.
 */
class Stealth {
 public:
    /**
     * @param rules                     Campaign profile whose class rules identify the Mateira.
     */
    explicit Stealth(const CampaignRules *rules);

    /**
     * Updates the active Mateira, the broken stealth timer and whether the party is running.
     *
     * @param party                     Party members in party order.
     * @param partyPos                  Party world position.
     * @param dtSeconds                 Realtime seconds since the previous call.
     * @param walkSpeed                 Party walking speed in units per realtime second.
     */
    void update(std::span<const CampaignStealthMember> party, Vec3f partyPos, float dtSeconds, float walkSpeed);

    /**
     * @param distance                  MM7 distance at which an enemy notices the party.
     * @param alreadyNoticed            Whether the enemy has already noticed the party.
     * @return                          Distance at which the enemy notices the party.
     */
    double enemyNoticeDistance(double distance, bool alreadyNoticed) const;

    /**
     * @param attacker                  Party character that attacked an enemy.
     * @param targetAlreadyNoticed      Whether the enemy had already noticed the party before the attack.
     * @return                          Whether the attack is a stealth attack.
     */
    bool isStealthAttack(const CampaignStealthMember &attacker, bool targetAlreadyNoticed) const;

    /**
     * @param damage                    Damage rolled for the strike.
     * @return                          Damage of a stealth attack.
     */
    int applyStealthAttackBonus(int damage) const;

    /**
     * @return                          Message shown on the status bar after a stealth attack.
     */
    std::string_view stealthAttackMessage() const;

    /**
     * Breaks stealth for the configured duration.
     */
    void breakStealth();

 private:
    bool active() const;
    bool isMateira(const CampaignStealthMember &member) const;

    const CampaignRules *_rules = nullptr;
    float _suppressedSeconds = 0.0f;
    int _mateiraSkillLevel = 0;
    bool _hasActiveMateira = false;
    Vec3f _lastPartyPos;
    bool _hasLastPartyPos = false;
    bool _running = false;
};
