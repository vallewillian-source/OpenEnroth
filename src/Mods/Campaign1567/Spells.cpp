#include "Spells.h"

Campaign1567Spells::Campaign1567Spells() {
    _pajelanca = {
        SPELL_LIGHT_LIGHT_BOLT,
        SPELL_LIGHT_DESTROY_UNDEAD,
        SPELL_LIGHT_DISPEL_MAGIC,
        SPELL_LIGHT_PARALYZE,
    };
    _antepassados = {
        SPELL_DARK_REANIMATE,
        SPELL_DARK_TOXIC_CLOUD,
        SPELL_DARK_VAMPIRIC_WEAPON,
        SPELL_DARK_SHRINKING_RAY,
    };
    _rules = {{
        {SPELL_LIGHT_LIGHT_BOLT, CampaignSpellEffect::HEAL_ALLY, CampaignSpellTarget::CHARACTER, SPELL_BODY_FIRST_AID},
        {SPELL_LIGHT_DESTROY_UNDEAD, CampaignSpellEffect::CURE_POISON_DISEASE, CampaignSpellTarget::CHARACTER,
         SPELL_BODY_CURE_POISON},
        {SPELL_LIGHT_DISPEL_MAGIC, CampaignSpellEffect::SLOW_NEARBY, CampaignSpellTarget::NONE, SPELL_EARTH_SLOW},
        {SPELL_LIGHT_PARALYZE, CampaignSpellEffect::DAMAGE_TARGET, CampaignSpellTarget::ACTOR, SPELL_LIGHT_LIGHT_BOLT},
        {SPELL_DARK_REANIMATE, CampaignSpellEffect::PARTY_DEFENSE, CampaignSpellTarget::NONE, SPELL_EARTH_STONESKIN},
        {SPELL_DARK_TOXIC_CLOUD, CampaignSpellEffect::PARTY_ATTACK, CampaignSpellTarget::NONE, SPELL_SPIRIT_BLESS},
        {SPELL_DARK_VAMPIRIC_WEAPON, CampaignSpellEffect::REGENERATE_ALLY, CampaignSpellTarget::CHARACTER,
         SPELL_BODY_REGENERATION},
        {SPELL_DARK_SHRINKING_RAY, CampaignSpellEffect::DAMAGE_AND_FEAR, CampaignSpellTarget::ACTOR,
         SPELL_SPIRIT_SPIRIT_LASH},
    }};
}

std::optional<CampaignSpellRules> Campaign1567Spells::rulesFor(SpellId spell) const {
    for (const CampaignSpellRules &rules : _rules)
        if (rules.spell == spell)
            return rules;
    return std::nullopt;
}

std::span<const SpellId> Campaign1567Spells::bookSpells(MagicSchool school) const {
    if (school == MAGIC_SCHOOL_LIGHT)
        return _pajelanca;
    if (school == MAGIC_SCHOOL_DARK)
        return _antepassados;
    return {};
}
