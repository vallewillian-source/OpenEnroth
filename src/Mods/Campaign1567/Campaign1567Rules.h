#pragma once

#include <array>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "Engine/ModHooks/CampaignRules.h"

#include "Spells.h"
#include "Stealth.h"

/**
 * 1567 campaign profile with five party members, five extra faces and five campaign classes.
 */
class Campaign1567Rules final : public CampaignRules {
 public:
    Campaign1567Rules();
    virtual ~Campaign1567Rules() = default;

    virtual bool enabled() const override;
    virtual int partySize() const override;
    virtual std::span<const CampaignFaceRules> extraFaces() const override;
    virtual std::optional<Class> classForFace(int face) const override;
    virtual std::optional<int> faceForClass(Class classType) const override;
    virtual const CampaignClassRules *classRules(Class classType) const override;
    virtual std::optional<CampaignSpellRules> spellRules(SpellId spell) const override;
    virtual std::span<const SpellId> spellbookSpells(MagicSchool school) const override;
    virtual void updateStealth(std::span<const CampaignStealthMember> party, Vec3f partyPos, float dtSeconds,
                               float walkSpeed) const override;
    virtual double enemyNoticeDistance(double distance, bool alreadyNoticed) const override;
    virtual bool isStealthAttack(const CampaignStealthMember &attacker, bool targetAlreadyNoticed) const override;
    virtual int applyStealthAttackBonus(int damage) const override;
    virtual std::string_view stealthAttackMessage() const override;
    virtual void breakStealth() const override;

 private:
    std::array<CampaignFaceRules, 5> _faces;
    std::vector<std::pair<Class, CampaignClassRules>> _classes;
    mutable Stealth _stealth;
    Campaign1567Spells _spells;
};
