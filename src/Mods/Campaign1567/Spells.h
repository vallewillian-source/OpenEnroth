#pragma once

#include <array>
#include <optional>
#include <span>

#include "Engine/ModHooks/CampaignRules.h"

/**
 * Behaviors of the eight campaign spell slots, ids 78 to 81 for Pajelança and ids 89 to 92 for Saber dos
 * Antepassados.
 */
class Campaign1567Spells {
 public:
    Campaign1567Spells();

    /**
     * @param spell                     Regular spell id.
     * @return                          Campaign behavior of a redefined spell, or nullopt for an MM7 spell.
     */
    std::optional<CampaignSpellRules> rulesFor(SpellId spell) const;

    /**
     * @param school                    Magic school.
     * @return                          Campaign spells of the school in display order, empty for MM7-only pages.
     */
    std::span<const SpellId> bookSpells(MagicSchool school) const;

 private:
    std::array<CampaignSpellRules, 8> _rules;
    std::array<SpellId, 4> _pajelanca;
    std::array<SpellId, 4> _antepassados;
};
