#include <algorithm>
#include <array>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/EngineGlobals.h"
#include "Engine/Objects/CharacterEnumFunctions.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Localization.h"
#include "Engine/ModHooks/CampaignRules.h"
#include "Engine/Resources/ResourceManager.h"
#include "Engine/Party.h"
#include "Engine/Random/Random.h"
#include "Engine/Tables/ItemTable.h"
#include "Engine/Tables/IconFrameTable.h"
#include "Engine/TurnEngine/TurnEngine.h"
#include "Engine/Spells/SpellEnumFunctions.h"
#include "Engine/Timer.h"

#include "GUI/GUIButton.h"
#include "GUI/GUIFont.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/UI/UIPartyCreation.h"

#include "Io/Mouse.h"
#include "Io/KeyboardInputHandler.h"

#include "Media/Audio/AudioPlayer.h"

#include "Library/Logger/Logger.h"


std::shared_ptr<GraphicsImage> ui_partycreation_top;
std::shared_ptr<GraphicsImage> ui_partycreation_sky_scroller;

std::shared_ptr<GraphicsImage> ui_partycreation_left;
std::shared_ptr<GraphicsImage> ui_partycreation_right;
std::shared_ptr<GraphicsImage> ui_partycreation_minus;
std::shared_ptr<GraphicsImage> ui_partycreation_plus;
std::shared_ptr<GraphicsImage> ui_partycreation_buttmake2;
std::shared_ptr<GraphicsImage> ui_partycreation_buttmake;

std::shared_ptr<GraphicsImage> ui_partycreation_character_frame;

std::array<std::shared_ptr<GraphicsImage>, 9> ui_partycreation_class_icons;
std::array<std::shared_ptr<GraphicsImage>, 30> ui_partycreation_portraits;

std::array<std::shared_ptr<GraphicsImage>, 19> ui_partycreation_arrow_r;
std::array<std::shared_ptr<GraphicsImage>, 19> ui_partycreation_arrow_l;


std::array<GUIButton*, PartyMembers::CAPACITY> pCreationUI_BtnPressRight2;
std::array<GUIButton*, PartyMembers::CAPACITY> pCreationUI_BtnPressLeft2;
std::array<GUIButton*, PartyMembers::CAPACITY> pCreationUI_BtnPressLeft;
std::array<GUIButton*, PartyMembers::CAPACITY> pCreationUI_BtnPressRight;

GUIButton* pPlayerCreationUI_BtnReset;
GUIButton* pPlayerCreationUI_BtnOK;
GUIButton* pPlayerCreationUI_BtnPlus;
GUIButton* pPlayerCreationUI_BtnMinus;



static Duration errorMessageExpireTime; // expiration time (anim timer) of error message

static const int ARROW_SPIN_PERIOD_MS = 475;

bool PartyCreationUI_LoopInternal();

namespace {

struct CreationLayout {
    int count = 4;
    bool twoLineClass = false;
    std::array<int, 5> columnStart = {};
    std::array<int, 5> columnWidth = {};
    std::array<int, 5> frameX = {};
    std::array<int, 5> portraitX = {};
    std::array<int, 5> leftArrowX = {};
    std::array<int, 5> rightArrowX = {};
    std::array<int, 5> nameButtonX = {};
    std::array<int, 5> nameButtonWidth = {};
    std::array<int, 5> nameTextX = {};
    std::array<int, 5> nameDrawWidth = {};
    std::array<int, 5> nameInputWidth = {};
    std::array<int, 5> classIconX = {};
    std::array<int, 5> raceTextX = {};
    std::array<int, 5> textX = {};
    std::array<int, 5> statX = {};
    std::array<int, 5> statNumber = {};
    std::array<int, 5> skillX = {};
    std::array<int, 5> skillWidth = {};
    std::array<int, 5> selectX = {};
    std::array<int, 5> selectWidth = {};
    std::array<int, 5> statButtonX = {};
    std::array<int, 5> statButtonWidth = {};
    int nameButtonY = 120;
    int nameY = 124;
    int raceTextY = 28;
    int classIconY = 50;
    int classTextY = 100;
    int statY = 169;
    int skillHeadingY = 291;
    int skillY = 311;
    int faceArrowY = 32;
    int voiceArrowY = 103;
};

CreationLayout makeLayout4() {
    CreationLayout layout;
    layout.count = 4;
    layout.columnStart = {{8, 166, 324, 482}};
    layout.columnWidth = {{149, 149, 149, 149}};
    layout.frameX = {{12, 171, 329, 488}};
    layout.portraitX = {{17, 176, 335, 494}};
    layout.leftArrowX = {{10, 169, 327, 486}};
    layout.rightArrowX = {{74, 233, 391, 549}};
    layout.nameButtonX = {{8, 166, 324, 482}};
    layout.nameButtonWidth = {{145, 145, 145, 145}};
    layout.nameTextX = {{18, 177, 336, 495}};
    layout.nameDrawWidth = {{130, 130, 130, 130}};
    layout.nameInputWidth = {{120, 120, 120, 120}};
    layout.classIconX = {{95, 254, 413, 572}};
    layout.raceTextX = {{90, 249, 408, 567}};
    layout.textX = {{18, 177, 336, 495}};
    layout.statX = {{32, 190, 348, 506}};
    layout.statNumber = {{493, 335, 177, 19}};
    layout.skillX = {{8, 166, 324, 482}};
    layout.skillWidth = {{150, 150, 150, 150}};
    layout.selectX = {{5, 163, 321, 479}};
    layout.selectWidth = {{153, 153, 153, 153}};
    layout.statButtonX = {{23, 181, 339, 497}};
    layout.statButtonWidth = {{120, 120, 120, 120}};
    return layout;
}

CreationLayout makeLayout5() {
    CreationLayout layout;
    layout.count = 5;
    layout.twoLineClass = true;
    layout.columnStart = {{8, 135, 262, 388, 514}};
    layout.columnWidth = {{119, 119, 118, 118, 118}};
    layout.frameX = {{12, 139, 266, 392, 518}};
    layout.portraitX = {{17, 144, 271, 397, 523}};
    layout.leftArrowX = {{10, 137, 264, 390, 516}};
    layout.rightArrowX = {{74, 201, 328, 454, 580}};
    layout.nameButtonX = {{8, 135, 262, 388, 514}};
    layout.nameButtonWidth = {{115, 115, 114, 114, 114}};
    layout.nameTextX = {{18, 145, 272, 398, 524}};
    layout.nameDrawWidth = {{99, 99, 98, 98, 98}};
    layout.nameInputWidth = {{99, 99, 98, 98, 98}};
    layout.classIconX = {{78, 205, 332, 458, 584}};
    layout.raceTextX = {{82, 209, 336, 462, 588}};
    layout.textX = {{18, 145, 272, 398, 524}};
    layout.statX = {{18, 145, 272, 398, 524}};
    layout.statNumber = {{522, 395, 269, 143, 17}};
    layout.skillX = {{12, 139, 266, 392, 518}};
    layout.skillWidth = {{111, 111, 110, 110, 110}};
    layout.selectX = {{5, 132, 259, 385, 511}};
    layout.selectWidth = {{122, 122, 121, 121, 121}};
    layout.statButtonX = {{12, 139, 266, 392, 518}};
    layout.statButtonWidth = {{111, 111, 110, 110, 110}};
    layout.raceTextY = 31;
    layout.statY = 176;
    return layout;
}

const CreationLayout &creationLayout() {
    static const CreationLayout layout4 = makeLayout4();
    static const CreationLayout layout5 = makeLayout5();
    return pParty->pCharacters.size() > 4 ? layout5 : layout4;
}

const CampaignClassRules *campaignClassRulesFor(const Character &character) {
    return campaignRules().classRules(character.classType);
}

Skill creationSkillByOrder(Character &character, int order) {
    const CampaignClassRules *rules = campaignClassRulesFor(character);
    if (!rules)
        return character.GetSkillIdxByOrder(order);
    if (order == 0 || order == 1)
        return order < static_cast<int>(rules->fixedSkills.size()) ? rules->fixedSkills[order] : SKILL_INVALID;
    if (order == 2 || order == 3) {
        int index = 0;
        for (Skill skill : rules->choiceSkills) {
            if (!character.pActiveSkills[skill])
                continue;
            if (index == order - 2)
                return skill;
            ++index;
        }
        return SKILL_INVALID;
    }
    if (order >= 4) {
        int index = order - 4;
        return index < static_cast<int>(rules->choiceSkills.size()) ? rules->choiceSkills[index] : SKILL_INVALID;
    }
    return SKILL_INVALID;
}

void applyCampaignSkills(Character &character) {
    const CampaignClassRules *rules = campaignClassRulesFor(character);
    if (!rules)
        return;
    character.pActiveSkills.fill(CombinedSkillValue());
    for (Skill skill : rules->fixedSkills)
        character.pActiveSkills[skill] = CombinedSkillValue::novice();
    for (Skill skill : rules->defaultChoiceSkills)
        character.pActiveSkills[skill] = CombinedSkillValue::novice();
    character.health = character.GetMaxHealth();
    character.mana = character.GetMaxMana();
}

std::vector<int> creationFaceList() {
    std::vector<int> faces;
    for (int face = 0; face < 20; ++face)
        faces.push_back(face);
    if (campaignRules().enabled())
        for (const CampaignFaceRules &rule : campaignRules().extraFaces())
            faces.push_back(rule.face);
    return faces;
}

std::optional<Sex> campaignFaceSex(int face) {
    if (!campaignRules().enabled())
        return std::nullopt;
    for (const CampaignFaceRules &rule : campaignRules().extraFaces())
        if (rule.face == face)
            return rule.sex;
    return std::nullopt;
}

void applyCreationFace(Character &character, int face) {
    if (std::optional<Sex> sex = campaignFaceSex(face)) {
        if (character.GetSexByVoice() != *sex)
            character.uVoiceID = *sex == SEX_MALE ? 0 : 4;
    } else {
        character.uVoiceID = face;
    }
    character.uCurrentFace = face;
    character.SetInitialStats();
    character.SetSexByVoice();
    character.RandomizeName();
}

Class campaignOldClassFallback(const CampaignClassRules *rules) {
    if (rules && !campaignRules().classRules(rules->baseClass))
        return rules->baseClass;
    return CLASS_KNIGHT;
}

void setCampaignCreationClass(Character &character, Class classType) {
    int oldFace = character.uCurrentFace;
    int newFace = oldFace;
    const CampaignClassRules *rules = campaignRules().classRules(classType);
    if (std::optional<int> paired = campaignRules().faceForClass(classType)) {
        newFace = *paired;
    } else if (std::optional<Sex> sex = campaignFaceSex(oldFace)) {
        newFace = *sex == SEX_FEMALE ? 4 : 0;
    }
    if (newFace != oldFace)
        applyCreationFace(character, newFace);
    character.ChangeClass(classType);
    if (rules)
        applyCampaignSkills(character);
}

void applyCampaignDefaultStats(Character &character, int index) {
    static constexpr std::array<std::array<int, 7>, 5> bonuses = {{
        {{6, 0, 0, 4, 0, 0, 0}},
        {{0, 0, 0, 0, 4, 4, 2}},
        {{0, 3, 5, 2, 0, 0, 0}},
        {{5, 0, 0, 2, 3, 0, 0}},
        {{4, 0, 3, 3, 0, 0, 0}},
    }};
    for (Attribute stat : allStatAttributes())
        character._stats[stat] += bonuses[index][std::to_underlying(stat)];
    character.health = character.GetMaxHealth();
    character.mana = character.GetMaxMana();
}

void setupCampaignDefaultParty() {
    if (!campaignRules().enabled())
        return;
    static constexpr std::array<Class, 5> defaultClasses = {{CLASS_DRUID, CLASS_RANGER, CLASS_MONK, CLASS_ARCHER, CLASS_PALADIN}};
    for (int i = 0; i < std::min<int>(pParty->pCharacters.size(), defaultClasses.size()); ++i) {
        setCampaignCreationClass(pParty->pCharacters[i], defaultClasses[i]);
        applyCampaignDefaultStats(pParty->pCharacters[i], i);
    }
}

void changeCreationFace(int charIndex, bool next) {
    Character &character = pParty->pCharacters[charIndex];
    std::vector<int> faces = creationFaceList();
    int index = 0;
    for (int i = 0; i < faces.size(); ++i)
        if (faces[i] == character.uCurrentFace) {
            index = i;
            break;
        }
    if (next)
        index = (index + 1) % faces.size();
    else
        index = (index + faces.size() - 1) % faces.size();
    int newFace = faces[index];
    if (campaignRules().enabled()) {
        if (std::optional<Class> paired = campaignRules().classForFace(newFace)) {
            applyCreationFace(character, newFace);
            character.ChangeClass(*paired);
            applyCampaignSkills(character);
        } else {
            const CampaignClassRules *rules = campaignClassRulesFor(character);
            applyCreationFace(character, newFace);
            if (rules)
                character.ChangeClass(campaignOldClassFallback(rules));
        }
    } else {
        applyCreationFace(character, newFace);
    }
    pGUIWindow_CurrentMenu->pCurrentPosActiveItem =
        (pGUIWindow_CurrentMenu->pCurrentPosActiveItem -
            pGUIWindow_CurrentMenu->pStartingPosActiveItem) %
        7 +
        pGUIWindow_CurrentMenu->pStartingPosActiveItem + 7 * charIndex;
    uPlayerCreationUI_SelectedCharacter = charIndex;
}

std::shared_ptr<GraphicsImage> loadCreationPortrait(int face) {
    std::string name = fmt::format("{}01", pPlayerPortraitsNames[face]);
    if (face >= 25 && face <= 29 && !engine->resources()->hasIcon(name))
        name = fmt::format("{}01", pPlayerPortraitsNames[playerFaceArtFallback(face)]);
    return assets->getIcon(name);
}

} // namespace

bool PlayerCreation_Choose4Skills() {
    for (const auto& character : pParty->pCharacters) {
        int skills_count = 0;
        for (Skill i : allVisibleSkills())
            if (character.pActiveSkills[i])
                ++skills_count;

        if (skills_count != 4) return false;
    }

    return true;
}

void CreateParty_EventLoop() {
    auto pPlayer = pParty->pCharacters.data();
    while (engine->_messageQueue->haveMessages()) {
        UIMessageType msg;
        int param, param2;
        engine->_messageQueue->popMessage(&msg, &param, &param2);

        switch (msg) {
        case UIMSG_PlayerCreation_SelectAttribute:
        {
            pGUIWindow_CurrentMenu->pCurrentPosActiveItem =
                (pGUIWindow_CurrentMenu->pCurrentPosActiveItem -
                    pGUIWindow_CurrentMenu->pStartingPosActiveItem) %
                7 +
                pGUIWindow_CurrentMenu->pStartingPosActiveItem + 7 * param;
            uPlayerCreationUI_SelectedCharacter = param;
            pAudioPlayer->playUISound(SOUND_SelectingANewCharacter);
            break;
        }
        case UIMSG_PlayerCreation_VoicePrev:
        {
            Sex sex = pParty->pCharacters[param].GetSexByVoice();
            do {
                if (pParty->pCharacters[param].uVoiceID == 0) {
                    pParty->pCharacters[param].uVoiceID = 19;
                } else {
                    --pParty->pCharacters[param].uVoiceID;
                }
            } while (pParty->pCharacters[param].GetSexByVoice() != sex);
            auto pButton = pCreationUI_BtnPressLeft2[param];

            new OnButtonClick(pButton->rect.topLeft(), {0, 0}, pButton, std::string(), false);
            pAudioPlayer->playUISound(SOUND_SelectingANewCharacter);
            pAudioPlayer->stopVoiceSounds();
            pParty->pCharacters[param].playReaction(SPEECH_PICK_ME);
            break;
        }
        case UIMSG_PlayerCreation_VoiceNext:
        {
            Sex sex = pParty->pCharacters[param].GetSexByVoice();
            do {
                pParty->pCharacters[param].uVoiceID =
                    (pParty->pCharacters[param].uVoiceID + 1) % 20;
            } while (pParty->pCharacters[param].GetSexByVoice() != sex);
            auto pButton = pCreationUI_BtnPressRight2[param];
            new OnButtonClick(pButton->rect.topLeft(), {0, 0}, pButton, std::string(), false);
            pAudioPlayer->playUISound(SOUND_SelectingANewCharacter);
            pAudioPlayer->stopVoiceSounds();
            pParty->pCharacters[param].playReaction(SPEECH_PICK_ME);
            break;
        }
        case UIMSG_PlayerCreation_FacePrev:
            changeCreationFace(param, false);
            new OnButtonClick(pCreationUI_BtnPressLeft[param]->rect.topLeft(), {0, 0},
                pCreationUI_BtnPressLeft[param], std::string(), false);
            pAudioPlayer->playUISound(SOUND_SelectingANewCharacter);
            pAudioPlayer->stopVoiceSounds();
            pParty->pCharacters[param].playReaction(SPEECH_PICK_ME);
            break;
        case UIMSG_PlayerCreation_FaceNext:
            changeCreationFace(param, true);
            new OnButtonClick(pCreationUI_BtnPressRight[param]->rect.topLeft(), {0, 0},
                pCreationUI_BtnPressRight[param], std::string(), false);
            pAudioPlayer->playUISound(SOUND_SelectingANewCharacter);
            pAudioPlayer->stopVoiceSounds();
            pParty->pCharacters[param].playReaction(SPEECH_PICK_ME);
            break;
        case UIMSG_PlayerCreationClickPlus:
            new OnButtonClick({613, 393}, {0, 0}, pPlayerCreationUI_BtnPlus, std::string(), false);
            pPlayer[uPlayerCreationUI_SelectedCharacter].IncreaseAttribute(
                static_cast<Attribute>((pGUIWindow_CurrentMenu->pCurrentPosActiveItem - pGUIWindow_CurrentMenu->pStartingPosActiveItem) % 7));
            pAudioPlayer->playUISound(SOUND_ClickMinus);
            break;
        case UIMSG_PlayerCreationClickMinus:
            new OnButtonClick({523, 393}, {0, 0}, pPlayerCreationUI_BtnMinus, std::string(), false);
            pPlayer[uPlayerCreationUI_SelectedCharacter].DecreaseAttribute(
                static_cast<Attribute>((pGUIWindow_CurrentMenu->pCurrentPosActiveItem - pGUIWindow_CurrentMenu->pStartingPosActiveItem) % 7));
            pAudioPlayer->playUISound(SOUND_ClickPlus);
            break;
        case UIMSG_PlayerCreationSelectActiveSkill: {
            Character &selected = pParty->pCharacters[uPlayerCreationUI_SelectedCharacter];
            if (creationSkillByOrder(selected, 3) == SKILL_INVALID) {
                Skill skill = creationSkillByOrder(selected, param + 4);
                if (skill != SKILL_INVALID)
                    selected.pActiveSkills[skill] = CombinedSkillValue::novice();
            }
            pAudioPlayer->playUISound(SOUND_ClickSkill);
            break;
        }
        case UIMSG_PlayerCreationSelectClass: {
            Character &selected = pParty->pCharacters[uPlayerCreationUI_SelectedCharacter];
            Class classType = static_cast<Class>(param);
            if (campaignRules().enabled())
                setCampaignCreationClass(selected, classType);
            else
                selected.ChangeClass(classType);
            pAudioPlayer->playUISound(SOUND_SelectingANewCharacter);
            break;
        }
        case UIMSG_PlayerCreationClickOK:
            new OnButtonClick({580, 431}, {0, 0}, pPlayerCreationUI_BtnOK);
            if (CharacterCreation_GetUnspentAttributePointCount() || !PlayerCreation_Choose4Skills()) {
                errorMessageExpireTime = animTimer->time() + Duration::fromRealtimeSeconds(4); // show message for 4 seconds
            } else {
                uGameState = GAME_STATE_STARTING_NEW_GAME;
            }
            break;
        case UIMSG_PlayerCreationClickReset:
            new OnButtonClick({527, 431}, {0, 0}, pPlayerCreationUI_BtnReset);
            pParty->Reset();
            setupCampaignDefaultParty();
            break;
        case UIMSG_PlayerCreationRemoveUpSkill:
        {
            int v4;
            v4 = pGUIWindow_CurrentMenu->pCurrentPosActiveItem - pGUIWindow_CurrentMenu->pStartingPosActiveItem;
            pGUIWindow_CurrentMenu->pCurrentPosActiveItem = v4 % 7 + pGUIWindow_CurrentMenu->pStartingPosActiveItem + 7 * param;
            Skill skill = creationSkillByOrder(pParty->pCharacters[param], 2);
            if (skill != SKILL_INVALID)
                pParty->pCharacters[param].pActiveSkills[skill] = CombinedSkillValue::none();
            break;
        }
        case UIMSG_PlayerCreationRemoveDownSkill:
        {
            int v4;
            v4 = pGUIWindow_CurrentMenu->pCurrentPosActiveItem - pGUIWindow_CurrentMenu->pStartingPosActiveItem;
            pGUIWindow_CurrentMenu->pCurrentPosActiveItem = v4 % 7 + pGUIWindow_CurrentMenu->pStartingPosActiveItem + 7 * param;
            Skill skill = creationSkillByOrder(pParty->pCharacters[param], 3);
            if (skill != SKILL_INVALID)
                pParty->pCharacters[param].pActiveSkills[skill] = CombinedSkillValue::none();
        } break;
        case UIMSG_PlayerCreationChangeName:
            pAudioPlayer->playUISound(SOUND_ClickSkill);
            uPlayerCreationUI_NameEditCharacter = param;
            keyboardInputHandler->StartTextInput(TEXT_INPUT_TEXT, 15, pGUIWindow_CurrentMenu.get());
            break;
        case UIMSG_Escape:
            if (!(engineFlags & ENGINE_ESCAPE_ENABLED)) break;
            if (GetCurrentMenuID() == MENU_MAIN ||
                GetCurrentMenuID() == MENU_MMT_MAIN_MENU ||
                GetCurrentMenuID() == MENU_CREATEPARTY ||
                GetCurrentMenuID() == MENU_NAMEPANELESC) {
                engine->_messageQueue->addMessageCurrentFrame(UIMSG_ChangeGameState, 0, 0);
            }
            break;
        case UIMSG_ChangeGameState:
            uGameState = GAME_FINISHED;
            break;
        default:
            break;
        }
    }
}

bool PartyCreationUI_Loop() {
    pAudioPlayer->MusicStop();
    gameTimer->setPaused(true);

    // This call is here b/c otherwise Character::timeToRecovery will be overwritten in the main loop from the
    // turn-based queue if we're currently in turn-based combat.
    pTurnEngine->End(false);

    pParty->Reset();
    pParty->createDefaultParty();
    setupCampaignDefaultParty();

    pNPCStats->pNPCData = pNPCStats->pOriginalNPCData;
    pNPCStats->pGroups = pNPCStats->pOriginalGroups;
    pNPCStats->pNPCData[3].flags |= NPC_HIRED; // Lady Margaret.

    pGUIWindow_CurrentMenu = std::make_unique<GUIWindow_PartyCreation>();
    return !PartyCreationUI_LoopInternal();
}

//----- (00495B39) --------------------------------------------------------
// void PlayerCreationUI_Draw()
void GUIWindow_PartyCreation::Update() {
    int pTextCenter;
    int pX;
    GUIButton *uPosActiveItem;
    int v17;
    Color pStatColor;
    Skill pSkillsType;
    Class uClassType;
    Color pColorText;
    Skill pSkillId;
    size_t pLenText;
    signed int v104;
    signed int pBonusNum;
    std::string pText;
    int v126;
    int pIntervalY;
    int pX_Numbers;
    int uX;
    int pIntervalX;
    int pCorrective;

    // move sky
    render->BeginScene2D();
    render->DrawQuad2D(main_menu_background, {0, 0});
    int sky_slider_anim_timer = static_cast<int>(std::fmod(animTimer->time().realtimeSecondsFloat() * 640.0 / 20, 640.0));
    render->DrawQuad2D(ui_partycreation_sky_scroller, {sky_slider_anim_timer, 2});
    render->DrawQuad2D(ui_partycreation_sky_scroller, {sky_slider_anim_timer - 640, 2});
    render->DrawQuad2D(ui_partycreation_top, {0, 0});

    const CreationLayout &layout = creationLayout();
    uPlayerCreationUI_SelectedCharacter = (pGUIWindow_CurrentMenu->pCurrentPosActiveItem - pGUIWindow_CurrentMenu->pStartingPosActiveItem) / 7;
    assert(uPlayerCreationUI_SelectedCharacter >= 0 && uPlayerCreationUI_SelectedCharacter < layout.count);
    pX = layout.frameX[uPlayerCreationUI_SelectedCharacter];

    pTextCenter = ui_partycreation_font->AlignText_Center(
        640, localization->str(LSTR_C_R_E_A_T_E_P_A_R_T_Y));
    DrawText(ui_partycreation_font.get(), {pTextCenter + 1, 0}, colorTable.White,
        localization->str(LSTR_C_R_E_A_T_E_P_A_R_T_Y), pGUIWindow_CurrentMenu->frameRect);

    for (int i = 0; i < layout.count; ++i)
        render->DrawQuad2D(ui_partycreation_portraits[pParty->pCharacters[i].uCurrentFace], {layout.portraitX[i], 35});

    // arrows
    render->DrawQuad2D(ui_partycreation_character_frame, {pX, 29});
    uPosActiveItem = pGUIWindow_CurrentMenu->GetControl(pGUIWindow_CurrentMenu->pCurrentPosActiveItem);
    // cycle arrows backwards
    int arrowAnimTextureNum = ui_partycreation_arrow_l.size() - 1 - (animTimer->time().realtimeMilliseconds() % ARROW_SPIN_PERIOD_MS) / (ARROW_SPIN_PERIOD_MS / ui_partycreation_arrow_l.size());
    render->DrawQuad2D(ui_partycreation_arrow_l[arrowAnimTextureNum], {uPosActiveItem->rect.x + uPosActiveItem->rect.w - 4, uPosActiveItem->rect.y});
    render->DrawQuad2D(ui_partycreation_arrow_r[arrowAnimTextureNum], {uPosActiveItem->rect.x - 12, uPosActiveItem->rect.y});

    pText = localization->str(LSTR_SKILLS);
    for (int i = pText.size() - 1; i >= 0; i--)
        pText[i] = toupper(pText[i]); // TODO(captainurist): #unicode this won't work with a Russian localization.

    pIntervalY = assets->pFontCreate->GetHeight() - 2;

    for (int i = 0; i < layout.count; ++i) {
        if (layout.twoLineClass) {
            std::string className = localization->expand(localization->className(pParty->pCharacters[i].classType));
            std::string wrapped = assets->pFontCreate->WrapText(className, layout.columnWidth[i] - 8, 0);
            size_t start = 0;
            for (int line = 0; line < 2 && start <= wrapped.size(); ++line) {
                size_t end = wrapped.find('\n', start);
                std::string_view lineText = std::string_view(wrapped).substr(start, end == std::string::npos ? std::string::npos : end - start);
                int lineWidth = assets->pFontCreate->GetLineWidth(lineText);
                int lineX = layout.columnStart[i] + std::max(0, (layout.columnWidth[i] - lineWidth) / 2);
                DrawText(assets->pFontCreate.get(), {lineX, 142 + line * 15}, colorTable.White, lineText, pGUIWindow_CurrentMenu->frameRect);
                if (end == std::string::npos)
                    break;
                start = end + 1;
            }
        } else {
            DrawText(assets->pFontCreate.get(), {layout.textX[i] + 73, layout.classTextY}, colorTable.White,
                localization->expand(localization->className(pParty->pCharacters[i].classType)), pGUIWindow_CurrentMenu->frameRect);
        }
        render->DrawQuad2D(ui_partycreation_class_icons[std::to_underlying(pParty->pCharacters[i].classType) / 4], {layout.classIconX[i], layout.classIconY});

        if (pGUIWindow_CurrentMenu->keyboard_input_status != WINDOW_INPUT_NONE && uPlayerCreationUI_NameEditCharacter == i) {
            switch (pGUIWindow_CurrentMenu->keyboard_input_status) {
            case WINDOW_INPUT_IN_PROGRESS: // press name panel
                v17 = pGUIWindow_CurrentMenu->DrawTextInRect(assets->pFontCreate.get(), {layout.nameTextX[i], layout.nameY}, colorTable.White,
                    keyboardInputHandler->GetTextInput(), layout.nameInputWidth[i], 1);
                DrawFlashingInputCursor(layout.nameTextX[i] + v17 + 2, layout.nameY, assets->pFontCreate.get(), pGUIWindow_CurrentMenu->frameRect);
                break;
            case WINDOW_INPUT_CONFIRMED: // press enter
                pGUIWindow_CurrentMenu->keyboard_input_status = WINDOW_INPUT_NONE;
                v126 = 0;
                for (int j = 0; j < keyboardInputHandler->GetTextInput().size(); ++j) // edit name
                    if (keyboardInputHandler->GetTextInput()[j] == ' ')
                        ++v126;
                if (keyboardInputHandler->GetTextInput().size() > 0 && v126 != keyboardInputHandler->GetTextInput().size())
                    pParty->pCharacters[i].name = keyboardInputHandler->GetTextInput();
                pGUIWindow_CurrentMenu->DrawTextInRect(assets->pFontCreate.get(), {layout.nameTextX[i], layout.nameY}, colorTable.White, pParty->pCharacters[i].name, layout.nameDrawWidth[i], 0);
                break;
            default:
                break;
            }
        } else {
            pGUIWindow_CurrentMenu->DrawTextInRect(assets->pFontCreate.get(), {layout.nameTextX[i], layout.nameY}, colorTable.White, pParty->pCharacters[i].name, layout.nameDrawWidth[i], 0);
        }

        std::string pRaceName = pParty->pCharacters[i].GetRaceName();
        if (layout.twoLineClass)
            DrawText(assets->pFontSmallnum.get(), {layout.raceTextX[i], layout.raceTextY}, colorTable.White, pRaceName, pGUIWindow_CurrentMenu->frameRect);
        else
            pGUIWindow_CurrentMenu->DrawTextInRect(assets->pFontCreate.get(), {layout.raceTextX[i], layout.raceTextY}, colorTable.White, pRaceName, layout.nameDrawWidth[i], 0);

        pTextCenter = assets->pFontCreate->AlignText_Center(layout.skillWidth[i], pText);
        DrawText(assets->pFontCreate.get(), {layout.skillX[i] + pTextCenter, layout.skillHeadingY}, colorTable.Tacha, pText, pGUIWindow_CurrentMenu->frameRect); // Skills

        int posY = layout.statY;
        int statNumber = layout.statNumber[i];
        int statX = layout.statX[i];

        auto str1 = fmt::format("{}\r{:03}{}", localization->str(LSTR_MIGHT), statNumber, pParty->pCharacters[i].GetActualMight());
        pStatColor = pParty->pCharacters[i].GetStatColor(ATTRIBUTE_MIGHT);
        DrawText(assets->pFontCreate.get(), {statX, posY}, pStatColor, str1, pGUIWindow_CurrentMenu->frameRect);

        auto str2 = fmt::format("{}\r{:03}{}", localization->str(LSTR_INTELLECT), statNumber, pParty->pCharacters[i].GetActualIntelligence());
        pStatColor = pParty->pCharacters[i].GetStatColor(ATTRIBUTE_INTELLIGENCE);
        DrawText(assets->pFontCreate.get(), {statX, pIntervalY + posY}, pStatColor, str2, pGUIWindow_CurrentMenu->frameRect);
        auto str3 = fmt::format("{}\r{:03}{}", localization->str(LSTR_PERSONALITY), statNumber, pParty->pCharacters[i].GetActualPersonality());
        pStatColor = pParty->pCharacters[i].GetStatColor(ATTRIBUTE_PERSONALITY);
        DrawText(assets->pFontCreate.get(), {statX, 2 * pIntervalY + posY}, pStatColor, str3, pGUIWindow_CurrentMenu->frameRect);

        auto str4 = fmt::format("{}\r{:03}{}", localization->str(LSTR_ENDURANCE), statNumber, pParty->pCharacters[i].GetActualEndurance());
        pStatColor = pParty->pCharacters[i].GetStatColor(ATTRIBUTE_ENDURANCE);
        DrawText(assets->pFontCreate.get(), {statX, 3 * pIntervalY + posY}, pStatColor, str4, pGUIWindow_CurrentMenu->frameRect);
        auto str5 = fmt::format("{}\r{:03}{}", localization->str(LSTR_ACCURACY), statNumber, pParty->pCharacters[i].GetActualAccuracy());
        pStatColor = pParty->pCharacters[i].GetStatColor(ATTRIBUTE_ACCURACY);
        DrawText(assets->pFontCreate.get(), {statX, 4 * pIntervalY + posY}, pStatColor, str5, pGUIWindow_CurrentMenu->frameRect);

        auto str6 = fmt::format("{}\r{:03}{}", localization->str(LSTR_SPEED), statNumber, pParty->pCharacters[i].GetActualSpeed());
        pStatColor = pParty->pCharacters[i].GetStatColor(ATTRIBUTE_SPEED);
        DrawText(assets->pFontCreate.get(), {statX, 5 * pIntervalY + posY}, pStatColor, str6, pGUIWindow_CurrentMenu->frameRect);
        auto str7 = fmt::format("{}\r{:03}{}", localization->str(LSTR_LUCK), statNumber, pParty->pCharacters[i].GetActualLuck());
        pStatColor = pParty->pCharacters[i].GetStatColor(ATTRIBUTE_LUCK);
        DrawText(assets->pFontCreate.get(), {statX, 6 * pIntervalY + posY}, pStatColor, str7, pGUIWindow_CurrentMenu->frameRect);

        posY = layout.skillY;
        int skillX = layout.skillX[i];
        int skillWidth = layout.skillWidth[i];

        pSkillsType = creationSkillByOrder(pParty->pCharacters[i], 0);
        pTextCenter = assets->pFontCreate->AlignText_Center(skillWidth, localization->skillName(pSkillsType));
        auto str8 = fmt::format("\t{:03}{}", pTextCenter, localization->skillName(pSkillsType));
        DrawText(assets->pFontCreate.get(), {skillX, posY}, colorTable.White, str8, pGUIWindow_CurrentMenu->frameRect);

        pSkillsType = creationSkillByOrder(pParty->pCharacters[i], 1);
        pTextCenter = assets->pFontCreate->AlignText_Center(skillWidth, localization->skillName(pSkillsType));
        auto str9 = fmt::format("\t{:03}{}", pTextCenter, localization->skillName(pSkillsType));
        DrawText(assets->pFontCreate.get(), {skillX, pIntervalY + posY}, colorTable.White, str9, pGUIWindow_CurrentMenu->frameRect);

        pSkillsType = creationSkillByOrder(pParty->pCharacters[i], 2);
        pTextCenter = assets->pFontCreate->AlignText_Center(skillWidth, localization->skillName(pSkillsType));
        auto str10 = fmt::format("\t{:03}{}", pTextCenter, localization->skillName(pSkillsType));
        pColorText = colorTable.Green;
        if (pSkillsType == SKILL_INVALID)
            pColorText = colorTable.Aqua;
        DrawText(assets->pFontCreate.get(), {skillX, 2 * pIntervalY + posY}, pColorText, str10, pGUIWindow_CurrentMenu->frameRect);

        pSkillsType = creationSkillByOrder(pParty->pCharacters[i], 3);
        pTextCenter = assets->pFontCreate->AlignText_Center(skillWidth, localization->skillName(pSkillsType));
        auto str11 = fmt::format("\t{:03}{}", pTextCenter, localization->skillName(pSkillsType));
        pColorText = colorTable.Green;
        if (pSkillsType == SKILL_INVALID)
            pColorText = colorTable.Aqua;
        DrawText(assets->pFontCreate.get(), {skillX, 3 * pIntervalY + posY}, pColorText, str11, pGUIWindow_CurrentMenu->frameRect);
    }

    pText = localization->str(LSTR_CLASS);
    for (int i = pText.size() - 1; i >= 0; i--)
        pText[i] = toupper(pText[i]); // TODO(captainurist): #unicode this won't work for Russian localization.

    uClassType = pParty->pCharacters[uPlayerCreationUI_SelectedCharacter].classType;
    pTextCenter = assets->pFontCreate->AlignText_Center(193, pText);
    DrawText(assets->pFontCreate.get(), {pTextCenter + 324, 395}, colorTable.Tacha, pText, pGUIWindow_CurrentMenu->frameRect); // Classes

    pColorText = colorTable.Aqua;
    if (uClassType != CLASS_KNIGHT)
        pColorText = colorTable.White;
    pTextCenter = assets->pFontCreate->AlignText_Center(65, localization->className(CLASS_KNIGHT));
    DrawText(assets->pFontCreate.get(), {pTextCenter + 323, 417}, pColorText, localization->className(CLASS_KNIGHT), pGUIWindow_CurrentMenu->frameRect);

    pColorText = colorTable.Aqua;
    if (uClassType != CLASS_PALADIN)
        pColorText = colorTable.White;
    pTextCenter =
        assets->pFontCreate->AlignText_Center(65, localization->className(CLASS_PALADIN));
    DrawText(assets->pFontCreate.get(), {pTextCenter + 323, pIntervalY + 417}, pColorText, localization->className(CLASS_PALADIN), pGUIWindow_CurrentMenu->frameRect);

    pColorText = colorTable.Aqua;
    if (uClassType != CLASS_RANGER)
        pColorText = colorTable.White;
    pTextCenter =
        assets->pFontCreate->AlignText_Center(65, localization->className(CLASS_RANGER));
    DrawText(assets->pFontCreate.get(), {pTextCenter + 323, 2 * pIntervalY + 417}, pColorText, localization->className(CLASS_RANGER), pGUIWindow_CurrentMenu->frameRect);

    pColorText = colorTable.Aqua;
    if (uClassType != CLASS_CLERIC)
        pColorText = colorTable.White;
    pTextCenter =
        assets->pFontCreate->AlignText_Center(65, localization->className(CLASS_CLERIC));
    DrawText(assets->pFontCreate.get(), {pTextCenter + 388, 417}, pColorText, localization->className(CLASS_CLERIC), pGUIWindow_CurrentMenu->frameRect);

    pColorText = colorTable.Aqua;
    if (uClassType != CLASS_DRUID)
        pColorText = colorTable.White;
    pTextCenter =
        assets->pFontCreate->AlignText_Center(65, localization->className(CLASS_DRUID));
    DrawText(assets->pFontCreate.get(), {pTextCenter + 388, pIntervalY + 417}, pColorText, localization->className(CLASS_DRUID), pGUIWindow_CurrentMenu->frameRect);

    pColorText = colorTable.Aqua;
    if (uClassType != CLASS_SORCERER)
        pColorText = colorTable.White;
    pTextCenter =
        assets->pFontCreate->AlignText_Center(65, localization->className(CLASS_SORCERER));
    DrawText(assets->pFontCreate.get(), {pTextCenter + 388, 2 * pIntervalY + 417}, pColorText, localization->className(CLASS_SORCERER), pGUIWindow_CurrentMenu->frameRect);

    pColorText = colorTable.Aqua;
    if (uClassType != CLASS_ARCHER)
        pColorText = colorTable.White;
    pTextCenter =
        assets->pFontCreate->AlignText_Center(65, localization->className(CLASS_ARCHER));
    DrawText(assets->pFontCreate.get(), {pTextCenter + 453, 417}, pColorText, localization->className(CLASS_ARCHER), pGUIWindow_CurrentMenu->frameRect);

    pColorText = colorTable.Aqua;
    if (uClassType != CLASS_MONK)
        pColorText = colorTable.White;
    pTextCenter =
        assets->pFontCreate->AlignText_Center(65, localization->className(CLASS_MONK));
    DrawText(assets->pFontCreate.get(), {pTextCenter + 453, pIntervalY + 417}, pColorText, localization->className(CLASS_MONK), pGUIWindow_CurrentMenu->frameRect);

    pColorText = colorTable.Aqua;
    if (uClassType != CLASS_THIEF)
        pColorText = colorTable.White;
    pTextCenter = assets->pFontCreate->AlignText_Center(65, localization->className(CLASS_THIEF));
    DrawText(assets->pFontCreate.get(), {pTextCenter + 453, 2 * pIntervalY + 417}, pColorText, localization->className(CLASS_THIEF), pGUIWindow_CurrentMenu->frameRect);

    pTextCenter = assets->pFontCreate->AlignText_Center(
        236, localization->str(LSTR_AVAILABLE_SKILLS));
    DrawText(assets->pFontCreate.get(), {pTextCenter + 37, 395}, colorTable.Tacha, localization->str(LSTR_AVAILABLE_SKILLS), pGUIWindow_CurrentMenu->frameRect);
    for (int i = 0; i < 9; ++i) {
        Character &selected = pParty->pCharacters[uPlayerCreationUI_SelectedCharacter];
        pSkillId = creationSkillByOrder(selected, i + 4);
        if (pSkillId == SKILL_INVALID)
            continue;
        pText = localization->skillName(pSkillId);
        // trim skills that are too long
        if (pText.size() > 13)
            pText.resize(12);
        if (pText == "Body Building")
            pText = "Body Build";
        if (pText.starts_with(' '))
            pText.clear();

        pCorrective = -10;
        //if ((signed int)pLenText < 8) // if ( (signed int)v124 > 2 )
        //    pCorrective = 0;
        pColorText = colorTable.Aqua;
        if (!pParty->pCharacters[uPlayerCreationUI_SelectedCharacter].pActiveSkills[pSkillId])
            pColorText = colorTable.White;

        pTextCenter = assets->pFontCreate->AlignText_Center(100, pText);
        DrawText(assets->pFontCreate.get(), {100 * (i / 3) + pTextCenter + pCorrective + 17, pIntervalY * (i % 3) + 417}, pColorText, pText, pGUIWindow_CurrentMenu->frameRect);
    }

    pTextCenter = assets->pFontCreate->AlignText_Center(
                0x5C, localization->str(LSTR_BONUS_1));
        DrawText(assets->pFontCreate.get(), {pTextCenter + 533, 394}, colorTable.Tacha, localization->str(LSTR_BONUS_1), pGUIWindow_CurrentMenu->frameRect);

    // force draw so overlays dont get muddled
    render->DrawTwodVerts();
    render->EndTextNew();

    pBonusNum = CharacterCreation_GetUnspentAttributePointCount();

    auto unspent_attribute_bonus_label = fmt::format("{}", pBonusNum);
    pTextCenter = assets->pFontCreate->AlignText_Center(84, unspent_attribute_bonus_label);
    DrawText(assets->pFontCreate.get(), {pTextCenter + 530, 410}, colorTable.White, unspent_attribute_bonus_label, pGUIWindow_CurrentMenu->frameRect);

    if (errorMessageExpireTime > animTimer->time()) {
        auto& sHint = pBonusNum < 0 ? localization->str(LSTR_YOU_CANT_SPEND_MORE_THAN_50_POINTS) : localization->str(LSTR_CREATE_PARTY_CANNOT_BE_COMPLETED_UNLESS);
        Recti popupRect(170, 140, 300, 100);
        DrawMessageBox(popupRect, sHint);
    }

    // force draw so overlays dont get muddled
    render->DrawTwodVerts();
    render->EndTextNew();
}

//----- (0049695A) --------------------------------------------------------
GUIWindow_PartyCreation::GUIWindow_PartyCreation() :
    GUIWindow(WINDOW_PARTY_CREATION, {0, 0}, render->GetRenderDimensions()) {
    engine->_messageQueue->clear();
    errorMessageExpireTime = Duration(); // Clear any lingering error popup from previous session.

    main_menu_background = assets->getIcon(campaignRules().enabled() ? "makeme5.pcx" : "makeme.pcx");

    current_screen_type = SCREEN_PARTY_CREATION;
    uPlayerCreationUI_SelectedCharacter = 0;
    int v0 = assets->pFontCreate->GetHeight() - 2;

    ui_partycreation_class_icons[0] = assets->getIcon("IC_KNIGHT");
    ui_partycreation_class_icons[1] = assets->getIcon("IC_THIEF");
    ui_partycreation_class_icons[2] = assets->getIcon("IC_MONK");
    ui_partycreation_class_icons[3] = assets->getIcon("IC_PALAD");
    ui_partycreation_class_icons[4] = assets->getIcon("IC_ARCH");
    ui_partycreation_class_icons[5] = assets->getIcon("IC_RANGER");
    ui_partycreation_class_icons[6] = assets->getIcon("IC_CLER");
    ui_partycreation_class_icons[7] = assets->getIcon("IC_DRUID");
    ui_partycreation_class_icons[8] = assets->getIcon("IC_SORC");

    ui_partycreation_top = assets->getIcon("MAKETOP");
    ui_partycreation_sky_scroller = assets->getIcon("MAKESKY");

    ui_partycreation_character_frame = assets->getIcon("aframe1");

    const CreationLayout &layout = creationLayout();
    for (int face = 0; face < 20; ++face)
        ui_partycreation_portraits[face] = loadCreationPortrait(face);
    if (campaignRules().enabled())
        for (const CampaignFaceRules &rule : campaignRules().extraFaces())
            ui_partycreation_portraits[rule.face] = loadCreationPortrait(rule.face);

    ui_partycreation_minus = assets->getIcon("buttminu");
    ui_partycreation_plus = assets->getIcon("buttplus");
    ui_partycreation_right = assets->getIcon("presrigh");
    ui_partycreation_left = assets->getIcon("presleft");

    // sprites number go from (1 to 19)
    assert(ui_partycreation_arrow_l.size() == 19);
    assert(ui_partycreation_arrow_r.size() == 19);
    for (int i = 0; i < ui_partycreation_arrow_l.size(); ++i) {
        ui_partycreation_arrow_l[i] = assets->getIcon(fmt::format("arrowl{}", i + 1));
        ui_partycreation_arrow_r[i] = assets->getIcon(fmt::format("arrowr{}", i + 1));
    }

    for (int characterIndex = 0; characterIndex < layout.count; characterIndex++)
        CreateButton(fmt::format("PartyCreation_NameButton{}", characterIndex), {layout.nameButtonX[characterIndex], layout.nameButtonY}, {layout.nameButtonWidth[characterIndex], 25}, BUTTON_TYPE_NORMAL, 0, UIMSG_PlayerCreationChangeName, characterIndex);

    for (int i = 0; i < layout.count; i++) {
        pCreationUI_BtnPressLeft[i] = CreateButton(fmt::format("PartyCreation_FaceLeft{}", i), {layout.leftArrowX[i], layout.faceArrowY}, {11, 13}, BUTTON_TYPE_NORMAL, 0,
                                                   UIMSG_PlayerCreation_FacePrev, i, INPUT_ACTION_INVALID, "", {ui_partycreation_left});
        pCreationUI_BtnPressRight[i] = CreateButton(fmt::format("PartyCreation_FaceRight{}", i), {layout.rightArrowX[i], layout.faceArrowY}, {11, 13}, BUTTON_TYPE_NORMAL, 0,
                                                    UIMSG_PlayerCreation_FaceNext, i, INPUT_ACTION_INVALID, "", {ui_partycreation_right});
        pCreationUI_BtnPressLeft2[i] = CreateButton(fmt::format("PartyCreation_VoiceLeft{}", i), {layout.leftArrowX[i], layout.voiceArrowY}, {11, 13}, BUTTON_TYPE_NORMAL, 0,
                                                    UIMSG_PlayerCreation_VoicePrev, i, INPUT_ACTION_INVALID, "", {ui_partycreation_left});
        pCreationUI_BtnPressRight2[i] = CreateButton(fmt::format("PartyCreation_VoiceRight{}", i), {layout.rightArrowX[i], layout.voiceArrowY}, {11, 13}, BUTTON_TYPE_NORMAL, 0,
                                                     UIMSG_PlayerCreation_VoiceNext, i, INPUT_ACTION_INVALID, "", {ui_partycreation_right});
    }

    for (int characterIndex = 0; characterIndex < layout.count; characterIndex++) {
        int skillX = layout.skillX[characterIndex];
        int skillWidth = layout.skillWidth[characterIndex];
        CreateButton({skillX, 308}, {skillWidth, v0}, BUTTON_TYPE_NORMAL, 0, UIMSG_48, characterIndex);
        CreateButton({skillX, v0 + 308}, {skillWidth, v0}, BUTTON_TYPE_NORMAL, 0, UIMSG_49, characterIndex);
        CreateButton(fmt::format("PartyCreation_RemoveSkill3_{}", characterIndex), {skillX, 2 * v0 + 308}, {skillWidth, v0}, BUTTON_TYPE_NORMAL, 0, UIMSG_PlayerCreationRemoveUpSkill, characterIndex);
        CreateButton(fmt::format("PartyCreation_RemoveSkill4_{}", characterIndex), {skillX, 3 * v0 + 308}, {skillWidth, v0}, BUTTON_TYPE_NORMAL, 0, UIMSG_PlayerCreationRemoveDownSkill, characterIndex);
    }

    static constexpr std::array<InputAction, PartyMembers::CAPACITY> characterActions = {{
        INPUT_ACTION_SELECT_CHAR_1, INPUT_ACTION_SELECT_CHAR_2, INPUT_ACTION_SELECT_CHAR_3,
        INPUT_ACTION_SELECT_CHAR_4, INPUT_ACTION_SELECT_CHAR_5
    }};
    for (int characterIndex = 0; characterIndex < layout.count; characterIndex++)
        CreateButton({layout.selectX[characterIndex], 21}, {layout.selectWidth[characterIndex], 365}, BUTTON_TYPE_NORMAL, 0, UIMSG_PlayerCreation_SelectAttribute, characterIndex, characterActions[characterIndex]);

    for (int characterIndex = 0; characterIndex < layout.count; characterIndex++) {
        for (int row = 0; row < 7; ++row) {
            CreateButton({layout.statButtonX[characterIndex], layout.statY + row * v0}, {layout.statButtonWidth[characterIndex], 20}, BUTTON_TYPE_NORMAL, 0, UIMSG_0, characterIndex * 7 + row);
        }
    }

    setKeyboardControlGroup(layout.count * 7, true, 7, layout.count * 10);

    static constexpr std::array<Class, 9> classes = {CLASS_KNIGHT, CLASS_PALADIN, CLASS_RANGER, CLASS_CLERIC, CLASS_DRUID, CLASS_SORCERER, CLASS_ARCHER, CLASS_MONK, CLASS_THIEF};
    for (int i = 0; i < 9; i++) {
        CreateButton(fmt::format("PartyCreation_Class{}", i), {323 + i / 3 * 65, i % 3 * v0 + 417}, {65, v0}, BUTTON_TYPE_NORMAL, 0,
                     UIMSG_PlayerCreationSelectClass, std::to_underlying(classes[i]));
    }

    int uControlParam = 0;
    do {
        int uX = -5;
        if (uControlParam <= 3)
            uX = 0;
        CreateButton(fmt::format("PartyCreation_AvailableSkill{}", uControlParam), {100 * (uControlParam / 3) + uX + 17, v0 * (uControlParam % 3) + 417},
                     {100, v0}, BUTTON_TYPE_NORMAL, 0, UIMSG_PlayerCreationSelectActiveSkill, uControlParam);
        ++uControlParam;
    } while (uControlParam < 9);

    ui_partycreation_buttmake = assets->getIcon("BUTTMAKE");
    ui_partycreation_buttmake2 = assets->getIcon("BUTTMAKE2");

    pPlayerCreationUI_BtnOK = CreateButton("PartyCreation_OK", {580, 431}, {51, 39}, BUTTON_TYPE_NORMAL, 0,
                                           UIMSG_PlayerCreationClickOK, 0, INPUT_ACTION_PARTY_CREATION_DONE, "",
                                           {ui_partycreation_buttmake});
    pPlayerCreationUI_BtnReset = CreateButton("PartyCreation_Clear", {527, 431}, {51, 39}, BUTTON_TYPE_NORMAL, 0,
                                              UIMSG_PlayerCreationClickReset, 0, INPUT_ACTION_PARTY_CREATION_CLEAR, "",
                                              {ui_partycreation_buttmake2});
    pPlayerCreationUI_BtnMinus = CreateButton("PartyCreation_Minus", {523, 393}, {20, 35}, BUTTON_TYPE_NORMAL, 0,
                                              UIMSG_PlayerCreationClickMinus, 0, INPUT_ACTION_PARTY_CREATION_DEC, "",
                                              {ui_partycreation_minus});
    pPlayerCreationUI_BtnPlus = CreateButton("PartyCreation_Plus", {613, 393}, {20, 35}, BUTTON_TYPE_NORMAL, 0,
                                             UIMSG_PlayerCreationClickPlus, 1, INPUT_ACTION_PARTY_CREATION_INC, "",
                                             {ui_partycreation_plus});

    ui_partycreation_font = GUIFont::LoadFont("cchar.fnt");
}

GUIWindow_PartyCreation::~GUIWindow_PartyCreation() {
    keyboardInputHandler->EndTextInput(this); // Names are edited in place.
    assets->evict(std::move(main_menu_background));
}

//----- (00497526) --------------------------------------------------------
bool PartyCreationUI_LoopInternal() {
    Item item;
    bool party_not_creation_flag;

    party_not_creation_flag = false;

    pGUIWindow_CurrentMenu->keyboard_input_status = WINDOW_INPUT_NONE;
    SetCurrentMenuID(MENU_CREATEPARTY);
    while (GetCurrentMenuID() == MENU_CREATEPARTY) {
        MessageLoopWithWait();

        animTimer->tick(); // This one is used for animations.

        // PlayerCreationUI_Draw();
        // MainMenu_EventLoop();
        CreateParty_EventLoop();
        render->BeginScene2D();
        GUI_UpdateWindows();
        render->Present();
        if (uGameState ==
            GAME_FINISHED) { // if click Esc in PlayerCreation Window
            party_not_creation_flag = true;
            SetCurrentMenuID(MENU_MAIN);
            continue;
        }
        if (uGameState ==
            GAME_STATE_STARTING_NEW_GAME) { // if click OK in PlayerCreation
                                            // Window
            uGameState = GAME_STATE_PLAYING;
            SetCurrentMenuID(MENU_NEWGAME);
            continue;
        }
    }

    pGUIWindow_CurrentMenu = nullptr;

    item.Reset();
    for (int i = 0; i < pParty->pCharacters.size(); ++i) {
        if (pParty->pCharacters[i].classType == CLASS_KNIGHT)
            pParty->pCharacters[i].sResMagicBase = 10;
        // TODO(pskelton): why just CHARACTER_BUFF_RESIST_WATER?
        pParty->pCharacters[i].pCharacterBuffs[CHARACTER_BUFF_RESIST_WATER].Reset();
        for (MagicSchool page : allMagicSchools()) {
            if (pParty->pCharacters[i].pActiveSkills[skillForMagicSchool(page)]) {
                pParty->pCharacters[i].lastOpenedSpellbookPage = page;
                break;
            }
        }
        pItemTable->generateItem(ITEM_TREASURE_LEVEL_2, RANDOM_ITEM_RING, &item);
        pParty->pCharacters[i].inventory.add(item);

        pParty->pCharacters[i].health = pParty->pCharacters[i].GetMaxHealth();
        pParty->pCharacters[i].mana = pParty->pCharacters[i].GetMaxMana();
        if (campaignRules().classRules(pParty->pCharacters[i].classType)) {
            for (InventoryEntry entry : pParty->pCharacters[i].inventory.entries())
                entry->SetIdentified();
            continue;
        }
        for (Skill j : allSkills()) {
            if (!pParty->pCharacters[i].pActiveSkills[j]) continue;

            switch (j) {
            case SKILL_STAFF:
                pParty->pCharacters[i].inventory.add(Item(ITEM_STAFF));
                break;
            case SKILL_SWORD:
                pParty->pCharacters[i].inventory.add(Item(ITEM_CRUDE_LONGSWORD));
                break;
            case SKILL_DAGGER:
                pParty->pCharacters[i].inventory.add(Item(ITEM_DAGGER));
                break;
            case SKILL_AXE:
                pParty->pCharacters[i].inventory.add(Item(ITEM_CRUDE_AXE));
                break;
            case SKILL_SPEAR:
                pParty->pCharacters[i].inventory.add(Item(ITEM_CRUDE_SPEAR));
                break;
            case SKILL_BOW:
                pParty->pCharacters[i].inventory.add(Item(ITEM_CROSSBOW));
                break;
            case SKILL_MACE:
                pParty->pCharacters[i].inventory.add(Item(ITEM_MACE));
                break;
            case SKILL_BLASTER:
                MM_ERROR("No blasters at startup :p");
                break;
            case SKILL_SHIELD:
                pParty->pCharacters[i].inventory.add(Item(ITEM_WOODEN_BUCKLER));
                break;
            case SKILL_LEATHER:
                pParty->pCharacters[i].inventory.add(Item(ITEM_LEATHER_ARMOR));
                break;
            case SKILL_CHAIN:
                pParty->pCharacters[i].inventory.add(Item(ITEM_CHAIN_MAIL));
                break;
            case SKILL_PLATE:
                pParty->pCharacters[i].inventory.add(Item(ITEM_PLATE_ARMOR));
                break;
            case SKILL_FIRE:
                pParty->pCharacters[i].inventory.add(Item(ITEM_SPELLBOOK_FIRE_BOLT));
                pParty->pCharacters[i].bHaveSpell[SPELL_FIRE_TORCH_LIGHT] = true;
                break;
            case SKILL_AIR:
                pParty->pCharacters[i].inventory.add(Item(ITEM_SPELLBOOK_FEATHER_FALL));
                pParty->pCharacters[i].bHaveSpell[SPELL_AIR_WIZARD_EYE] = true;
                break;
            case SKILL_WATER:
                pParty->pCharacters[i].inventory.add(Item(ITEM_SPELLBOOK_POISON_SPRAY));
                pParty->pCharacters[i].bHaveSpell[SPELL_WATER_AWAKEN] = true;
                break;
            case SKILL_EARTH:
                pParty->pCharacters[i].inventory.add(Item(ITEM_SPELLBOOK_SLOW));
                pParty->pCharacters[i].bHaveSpell[SPELL_EARTH_STUN] = true;
                break;
            case SKILL_SPIRIT:
                pParty->pCharacters[i].inventory.add(Item(ITEM_SPELLBOOK_BLESS));
                pParty->pCharacters[i].bHaveSpell[SPELL_SPIRIT_DETECT_LIFE] = true;
                break;
            case SKILL_MIND:
                pParty->pCharacters[i].inventory.add(Item(ITEM_SPELLBOOK_MIND_BLAST));
                pParty->pCharacters[i].bHaveSpell[SPELL_MIND_REMOVE_FEAR] = true;
                break;
            case SKILL_BODY:
                pParty->pCharacters[i].inventory.add(Item(ITEM_SPELLBOOK_HEAL));
                pParty->pCharacters[i].bHaveSpell[SPELL_BODY_CURE_WEAKNESS] = true;
                break;
            case SKILL_LIGHT:
            case SKILL_DARK:
                MM_ERROR("No light/dark magic at startup");
                break;
            case SKILL_DIPLOMACY:
                MM_ERROR("No diplomacy in mm7 (yet)");
                break;
            case SKILL_ITEM_ID:
            case SKILL_REPAIR:
            case SKILL_MEDITATION:
            case SKILL_PERCEPTION:
            case SKILL_TRAP_DISARM:
            case SKILL_LEARNING:
                pParty->pCharacters[i].inventory.add(Item(ITEM_POTION_BOTTLE));
                pParty->pCharacters[i].inventory.add(Item(grng->randomSample(allLevel1Reagents())));
                break;
            case SKILL_DODGE:
                pParty->pCharacters[i].inventory.add(Item(ITEM_LEATHER_BOOTS));
                break;
            case SKILL_UNARMED:
                pParty->pCharacters[i].inventory.add(Item(ITEM_GAUNTLETS));
                break;
            case SKILL_CLUB:
                // pParty->pCharacters[i].inventory.add(Item(ITEM_CLUB));
                break;
            default:
                break;
            }

            for (InventoryEntry entry : pParty->pCharacters[i].inventory.entries())
                entry->SetIdentified();
        }
    }

    pAudioPlayer->stopSounds();
    return party_not_creation_flag;
}
