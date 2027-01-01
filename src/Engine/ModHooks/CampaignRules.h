#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "Engine/Objects/CharacterEnums.h"
#include "Engine/Objects/ItemEnums.h"
#include "Engine/Spells/SpellEnums.h"

#include "Library/Geometry/Vec.h"

// Item ids 160 to 164 reserve the campaign items in the item table.
inline constexpr ItemId ITEM_CAMPAIGN_BOW = ITEM_160;
inline constexpr ItemId ITEM_CAMPAIGN_CLUB = ITEM_161;
inline constexpr ItemId ITEM_CAMPAIGN_SWORD = ITEM_162;
inline constexpr ItemId ITEM_CAMPAIGN_MATCHLOCK = ITEM_163;
inline constexpr ItemId ITEM_CAMPAIGN_CUIRASS = ITEM_164;

// Skill that the campaign uses for Furtividade.
inline constexpr Skill SKILL_CAMPAIGN_STEALTH = SKILL_THIEVERY;

/**
 * Campaign face added after the twenty MM7 faces.
 */
struct CampaignFaceRules {
    int face = 0; // Value of Character::uCurrentFace, from 25 to 29.
    Class classType = CLASS_KNIGHT; // Class paired with this face.
    Sex sex = SEX_MALE; // Sex used to pick a reused MM7 voice.
};

/**
 * Party member data the campaign stealth rules use.
 */
struct CampaignStealthMember {
    Class classType = CLASS_KNIGHT;
    int skillLevel = 0; // Level of SKILL_CAMPAIGN_STEALTH.
    bool canAct = false;
};

/**
 * Item a campaign class starts with.
 */
struct CampaignStartingItem {
    ItemId itemId = ITEM_NULL;
    ItemSlot slot = ITEM_SLOT_INVALID; // Equipped slot, or ITEM_SLOT_INVALID when the item starts in the bag.
};

/**
 * Rules of one campaign class.
 */
struct CampaignClassRules {
    Class baseClass = CLASS_KNIGHT; // MM7 class whose health, mana and initial stats the class uses.
    std::vector<Skill> fixedSkills;
    std::vector<Skill> choiceSkills;
    std::vector<Skill> defaultChoiceSkills;
    std::vector<Skill> specialtySkills; // Skills whose cap is specialtyMasteryCap, all other skills use otherMasteryCap.
    std::vector<CampaignStartingItem> startingItems;
    std::vector<SpellId> startingSpells;
    Mastery specialtyMasteryCap = MASTERY_MASTER;
    Mastery otherMasteryCap = MASTERY_EXPERT;
    bool allowsFirearms = true;
    bool allowsArmor = true; // Covers armor, shield, helmet, boots and gloves.
    bool allowsMagic = true; // Whether the class can learn magic skills.
    bool allowsScrolls = true; // Whether the class can cast from spell scrolls.
    bool allowsCuirass = false; // Whether the class can wear the campaign cuirass.
};

/**
 * What a campaign spell targets.
 */
enum class CampaignSpellTarget {
    NONE, // Cast immediately, affecting the party or nearby actors.
    CHARACTER, // One party member, picked by the player.
    ACTOR, // One actor, picked by the player or the quick cast target search.
};

/**
 * Which existing spell behavior a campaign spell reuses.
 */
enum class CampaignSpellEffect {
    NONE,
    HEAL_ALLY, // First Aid heal on one party member.
    CURE_POISON_DISEASE, // Cure Poison and Cure Disease on one party member.
    SLOW_NEARBY, // Earth Slow on actors in view within MassSpellDepth.
    DAMAGE_TARGET, // Light Bolt projectile damage on one actor.
    PARTY_DEFENSE, // Stone Skin armor class bonus on the party.
    PARTY_ATTACK, // Bless attack and ranged attack bonus on the party.
    REGENERATE_ALLY, // Body Regeneration on one party member.
    DAMAGE_AND_FEAR, // Spirit Lash damage and Mass Fear's afraid buff on one actor.
};

/**
 * Campaign behavior of one redefined spell slot.
 */
struct CampaignSpellRules {
    SpellId spell = SPELL_NONE; // MM7 spell slot redefined by the campaign.
    CampaignSpellEffect effect = CampaignSpellEffect::NONE;
    CampaignSpellTarget target = CampaignSpellTarget::NONE;
    SpellId reusedSpell = SPELL_NONE; // MM7 spell whose effect, visuals and damage are reused.
};

/**
 * Profile of the 1567 campaign.
 *
 * The engine calls this wherever game behavior differs between MM7 and the campaign. The default implementation
 * returns MM7 behavior and is used when the campaign is disabled.
 */
class CampaignRules {
 public:
    virtual ~CampaignRules() = default;

    /**
     * @return                          Whether the campaign profile is enabled.
     */
    virtual bool enabled() const = 0;

    /**
     * @return                          Party size, 4 for MM7 and 5 for the campaign.
     */
    virtual int partySize() const = 0;

    /**
     * @return                          Campaign-only faces in ascending order, empty for MM7.
     */
    virtual std::span<const CampaignFaceRules> extraFaces() const = 0;

    /**
     * @param face                      Value of Character::uCurrentFace.
     * @return                          Class paired with a campaign face, or nullopt for an unpaired face.
     */
    virtual std::optional<Class> classForFace(int face) const = 0;

    /**
     * @param classType                 Character class.
     * @return                          Campaign face paired with the class, or nullopt for an unpaired class.
     */
    virtual std::optional<int> faceForClass(Class classType) const = 0;

    /**
     * @param classType                 Character class.
     * @return                          Rules of the campaign class, or null for an MM7 class or when disabled.
     */
    virtual const CampaignClassRules *classRules(Class classType) const = 0;

    /**
     * @param spell                     Regular spell id.
     * @return                          Campaign behavior of a redefined spell, or nullopt for an MM7 spell.
     */
    virtual std::optional<CampaignSpellRules> spellRules(SpellId spell) const = 0;

    /**
     * @param school                    Magic school.
     * @return                          Spells shown on the campaign spellbook page in display order, or an empty span
     *                                  for MM7 pages.
     */
    virtual std::span<const SpellId> spellbookSpells(MagicSchool school) const = 0;

    /**
     * Updates the campaign stealth state from the party and its movement since the previous call. The engine calls
     * this before rebuilding the list of actors near the party.
     *
     * @param party                     Party members in party order.
     * @param partyPos                  Party world position.
     * @param dtSeconds                 Realtime seconds since the previous call.
     * @param walkSpeed                 Party walking speed in units per realtime second.
     */
    virtual void updateStealth(std::span<const CampaignStealthMember> party, Vec3f partyPos, float dtSeconds,
                               float walkSpeed) const = 0;

    /**
     * @param distance                  MM7 distance at which an enemy notices the party.
     * @param alreadyNoticed            Whether the enemy has already noticed the party.
     * @return                          Distance at which the enemy notices the party. Returns `distance` unchanged
     *                                  when the campaign is off.
     */
    virtual double enemyNoticeDistance(double distance, bool alreadyNoticed) const = 0;

    /**
     * @param attacker                  Party character that attacked an enemy.
     * @param targetAlreadyNoticed      Whether the enemy had already noticed the party before the attack.
     * @return                          Whether the attack is a stealth attack, which only the campaign Mateira gets
     *                                  against an enemy that had not noticed the party.
     */
    virtual bool isStealthAttack(const CampaignStealthMember &attacker, bool targetAlreadyNoticed) const = 0;

    /**
     * Boosts the damage of a stealth attack.
     *
     * @param damage                    Damage rolled for the strike.
     * @return                          Damage to apply.
     */
    virtual int applyStealthAttackBonus(int damage) const = 0;

    /**
     * @return                          Message shown on the status bar after a stealth attack, or an empty string
     *                                  when the campaign is off.
     */
    virtual std::string_view stealthAttackMessage() const = 0;

    /**
     * Breaks stealth for the configured duration after a party character attacks or is hit.
     */
    virtual void breakStealth() const = 0;
};

/**
 * @return                              MM7 defaults used when no campaign rules are installed.
 */
const CampaignRules &defaultCampaignRules();

/**
 * @return                              Active campaign rules, or MM7 defaults when the campaign is off.
 */
const CampaignRules &campaignRules();
