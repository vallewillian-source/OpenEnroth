#include "Campaign1567Rules.h"

#include <utility>

static CampaignClassRules makeTemiminoWarriorRules() {
    CampaignClassRules rules;
    rules.baseClass = CLASS_KNIGHT;
    rules.fixedSkills = {SKILL_BOW, SKILL_MACE};
    rules.choiceSkills = {SKILL_ARMSMASTER, SKILL_BODYBUILDING, SKILL_PERCEPTION, SKILL_DODGE, SKILL_LEARNING};
    rules.defaultChoiceSkills = {SKILL_ARMSMASTER, SKILL_BODYBUILDING};
    rules.specialtySkills = rules.fixedSkills;
    rules.startingItems = {
        {ITEM_CAMPAIGN_BOW, ITEM_SLOT_BOW},
        {ITEM_CAMPAIGN_CLUB, ITEM_SLOT_MAIN_HAND},
    };
    rules.allowsFirearms = false;
    rules.allowsArmor = false;
    return rules;
}

static CampaignClassRules makeTemiminoRangerRules() {
    CampaignClassRules rules;
    rules.baseClass = CLASS_THIEF;
    rules.fixedSkills = {SKILL_THIEVERY, SKILL_BOW};
    rules.choiceSkills = {SKILL_MACE, SKILL_PERCEPTION, SKILL_TRAP_DISARM, SKILL_DODGE, SKILL_LEARNING};
    rules.defaultChoiceSkills = {SKILL_MACE, SKILL_PERCEPTION};
    rules.specialtySkills = rules.fixedSkills;
    rules.startingItems = {
        {ITEM_CAMPAIGN_BOW, ITEM_SLOT_BOW},
        {ITEM_CAMPAIGN_CLUB, ITEM_SLOT_MAIN_HAND},
    };
    rules.allowsFirearms = false;
    rules.allowsArmor = false;
    return rules;
}

static CampaignClassRules makeTemiminoShamanRules() {
    CampaignClassRules rules;
    rules.baseClass = CLASS_CLERIC;
    rules.fixedSkills = {SKILL_LIGHT, SKILL_MEDITATION};
    rules.choiceSkills = {SKILL_ALCHEMY, SKILL_LEARNING, SKILL_MACE, SKILL_PERCEPTION, SKILL_MONSTER_ID};
    rules.defaultChoiceSkills = {SKILL_ALCHEMY, SKILL_LEARNING};
    rules.specialtySkills = rules.fixedSkills;
    rules.startingSpells = {
        SPELL_LIGHT_LIGHT_BOLT, // Sopro de Petim.
        SPELL_LIGHT_DESTROY_UNDEAD, // Tirar o Mal.
        SPELL_LIGHT_DISPEL_MAGIC, // Canto do Maracá.
        SPELL_LIGHT_PARALYZE, // Enxame de Marimbondos.
    };
    rules.allowsFirearms = false;
    rules.allowsArmor = false;
    return rules;
}

static CampaignClassRules makePortugueseSoldierRules() {
    CampaignClassRules rules;
    rules.baseClass = CLASS_KNIGHT;
    rules.fixedSkills = {SKILL_BLASTER, SKILL_SWORD};
    rules.choiceSkills = {SKILL_BOW, SKILL_PLATE, SKILL_ARMSMASTER, SKILL_BODYBUILDING, SKILL_REPAIR};
    rules.defaultChoiceSkills = {SKILL_BOW, SKILL_PLATE};
    rules.specialtySkills = rules.fixedSkills;
    rules.startingItems = {
        {ITEM_CAMPAIGN_MATCHLOCK, ITEM_SLOT_MAIN_HAND},
        {ITEM_CAMPAIGN_SWORD, ITEM_SLOT_INVALID},
        {ITEM_CAMPAIGN_BOW, ITEM_SLOT_BOW},
        {ITEM_CAMPAIGN_CUIRASS, ITEM_SLOT_ARMOUR},
    };
    rules.allowsMagic = false;
    rules.allowsScrolls = false;
    rules.allowsCuirass = true;
    return rules;
}

static CampaignClassRules makeFugitiveAfricanRules() {
    CampaignClassRules rules;
    rules.baseClass = CLASS_PALADIN;
    rules.fixedSkills = {SKILL_BLASTER, SKILL_DARK};
    rules.choiceSkills = {SKILL_SWORD, SKILL_BOW, SKILL_PERCEPTION, SKILL_BODYBUILDING, SKILL_LEARNING};
    rules.defaultChoiceSkills = {SKILL_SWORD, SKILL_BOW};
    rules.specialtySkills = rules.fixedSkills;
    rules.startingItems = {
        {ITEM_CAMPAIGN_MATCHLOCK, ITEM_SLOT_MAIN_HAND},
        {ITEM_CAMPAIGN_SWORD, ITEM_SLOT_INVALID},
        {ITEM_CAMPAIGN_BOW, ITEM_SLOT_BOW},
    };
    rules.startingSpells = {
        SPELL_DARK_REANIMATE, // Risco de Mpemba.
        SPELL_DARK_TOXIC_CLOUD, // Toque do Tabaque.
        SPELL_DARK_VAMPIRIC_WEAPON, // Mezinha de Raízes.
        SPELL_DARK_SHRINKING_RAY, // Voz dos Antepassados.
    };
    rules.allowsArmor = false; // Decision D3: the fugitive African does not wear armor.
    return rules;
}

Campaign1567Rules::Campaign1567Rules() : _stealth(this) {
    _faces = {{
        {25, CLASS_DRUID, SEX_MALE},
        {26, CLASS_RANGER, SEX_FEMALE},
        {27, CLASS_MONK, SEX_MALE},
        {28, CLASS_ARCHER, SEX_MALE},
        {29, CLASS_PALADIN, SEX_MALE},
    }};
    _classes = {
        {CLASS_DRUID, makeTemiminoWarriorRules()},
        {CLASS_RANGER, makeTemiminoRangerRules()},
        {CLASS_MONK, makeTemiminoShamanRules()},
        {CLASS_ARCHER, makePortugueseSoldierRules()},
        {CLASS_PALADIN, makeFugitiveAfricanRules()},
    };
}

bool Campaign1567Rules::enabled() const {
    return true;
}

int Campaign1567Rules::partySize() const {
    return 5;
}

std::span<const CampaignFaceRules> Campaign1567Rules::extraFaces() const {
    return _faces;
}

std::optional<Class> Campaign1567Rules::classForFace(int face) const {
    for (const CampaignFaceRules &rules : _faces)
        if (rules.face == face)
            return rules.classType;
    return std::nullopt;
}

std::optional<int> Campaign1567Rules::faceForClass(Class classType) const {
    for (const CampaignFaceRules &rules : _faces)
        if (rules.classType == classType)
            return rules.face;
    return std::nullopt;
}

const CampaignClassRules *Campaign1567Rules::classRules(Class classType) const {
    for (const auto &[cls, rules] : _classes)
        if (cls == classType)
            return &rules;
    return nullptr;
}

std::optional<CampaignSpellRules> Campaign1567Rules::spellRules(SpellId spell) const {
    return _spells.rulesFor(spell);
}

std::span<const SpellId> Campaign1567Rules::spellbookSpells(MagicSchool school) const {
    return _spells.bookSpells(school);
}

void Campaign1567Rules::updateStealth(std::span<const CampaignStealthMember> party, Vec3f partyPos, float dtSeconds,
                                      float walkSpeed) const {
    _stealth.update(party, partyPos, dtSeconds, walkSpeed);
}

double Campaign1567Rules::enemyNoticeDistance(double distance, bool alreadyNoticed) const {
    return _stealth.enemyNoticeDistance(distance, alreadyNoticed);
}

bool Campaign1567Rules::isStealthAttack(const CampaignStealthMember &attacker, bool targetAlreadyNoticed) const {
    return _stealth.isStealthAttack(attacker, targetAlreadyNoticed);
}

int Campaign1567Rules::applyStealthAttackBonus(int damage) const {
    return _stealth.applyStealthAttackBonus(damage);
}

std::string_view Campaign1567Rules::stealthAttackMessage() const {
    return _stealth.stealthAttackMessage();
}

void Campaign1567Rules::breakStealth() const {
    _stealth.breakStealth();
}
