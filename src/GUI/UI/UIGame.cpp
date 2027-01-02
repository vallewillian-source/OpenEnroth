#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include <cmath>
#include <vector>
#include <array>
#include <span>
#include <string>
#include <utility>
#include <memory>

#include "GUI/UI/UIGame.h"

#include "ItemGrid.h"
#include "Application/Game.h"

#include "Engine/AssetsManager.h"
#include "Engine/Engine.h"
#include "Engine/Resources/ResourceManager.h"
#include "Engine/EngineGlobals.h"
#include "Engine/mm7_data.h"
#include "Engine/Evt/Processor.h"
#include "Engine/Tables/DecorationTable.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Graphics/Outdoor.h"
#include "Engine/Graphics/Indoor.h"
#include "Engine/Graphics/AtlasLayout.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Sprites.h"
#include "Engine/Graphics/Viewport.h"
#include "Engine/Graphics/Vis.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Localization.h"
#include "Engine/MapEnumFunctions.h"
#include "Engine/Objects/Actor.h"
#include "Engine/Objects/Chest.h"
#include "Engine/Tables/ObjectTable.h"
#include "Engine/Objects/SpriteObject.h"
#include "Engine/Objects/NPC.h"
#include "Engine/Party.h"
#include "Engine/PartyStamina.h"
#include "Engine/Spells/Spells.h"
#include "Engine/Tables/IconFrameTable.h"
#include "Engine/Tables/PortraitFrameTable.h"
#include "Engine/Timer.h"
#include "Engine/TurnEngine/TurnEngine.h"

#include "GUI/GUIButton.h"
#include "GUI/GUIWindow.h"
#include "GUI/GUIMessageQueue.h"
#include "GUI/UI/Books/LloydsBook.h"
#include "GUI/UI/Books/TownPortalBook.h"
#include "GUI/UI/UICharacter.h"
#include "GUI/UI/UIDialogue.h"
#include "GUI/UI/UIHouses.h"
#include "GUI/UI/UIStatusBar.h"
#include "GUI/UI/UISpellbook.h"
#include "GUI/Hud/EffectsStripPanel.h"
#include "GUI/Hud/FollowersPanel.h"
#include "GUI/Hud/HudSkin.h"
#include "GUI/Hud/HudVisibility.h"
#include "GUI/Hud/LibraryPanel.h"
#include "GUI/Hud/MinimapPanel.h"
#include "GUI/Hud/StatusPanel.h"
#include "GUI/Widgets/MinimapWidget.h"

#include "Io/InputEnumFunctions.h"
#include "Io/Mouse.h"

#include "Media/Audio/AudioPlayer.h"
#include "Media/MediaPlayer.h"

#include "Core/Serialization/PlatformKeySerialization.h"

#include "Library/Logger/Logger.h"

std::array<int, 4> pHealthBarPos = {{23, 138, 251, 366}}; // was 22, 137
std::array<int, 4> pManaBarPos = {{102, 217, 331, 447}};
std::array<int, 5> pHealthBarPos5 = {{9, 101, 193, 285, 377}};
std::array<int, 5> pManaBarPos5 = {{88, 180, 272, 364, 456}};
extern const int pHealthManaBarYPos = 402;

std::array<unsigned int, 2> pHiredNPCsIconsOffsetsX = {{489, 559}};
std::array<unsigned int, 2> pHiredNPCsIconsOffsetsY = {{152, 152}};

std::array<Pointi, 14> pPartySpellbuffsUI_XYs = {{
    {477, 247},
    {497, 247},
    {522, 247},
    {542, 247},
    {564, 247},
    {581, 247},
    {614, 247},
    {477, 279},
    {497, 279},
    {522, 279},
    {542, 279},
    {564, 279},
    {589, 279},
    {612, 279}
}};

std::array<uint8_t, 14> pPartySpellbuffsUI_smthns = {
    {14, 1, 10, 4, 7, 2, 9, 3, 6, 15, 8, 3, 12, 0}};

std::array<PartyBuff, 14> spellBuffsAtRightPanel = {
    {PARTY_BUFF_FEATHER_FALL, PARTY_BUFF_RESIST_FIRE, PARTY_BUFF_RESIST_AIR,
     PARTY_BUFF_RESIST_WATER, PARTY_BUFF_RESIST_MIND, PARTY_BUFF_RESIST_EARTH,
     PARTY_BUFF_RESIST_BODY, PARTY_BUFF_HEROISM, PARTY_BUFF_HASTE,
     PARTY_BUFF_SHIELD, PARTY_BUFF_STONE_SKIN, PARTY_BUFF_PROTECTION_FROM_MAGIC,
     PARTY_BUFF_IMMOLATION, PARTY_BUFF_DAY_OF_GODS}};

std::array<int, 8> BtnTurnCoord = {
    {0xA4, 0x5D, 0x16, 0xB, 0x5, 0xD, 0x7, 0x3B}};

std::shared_ptr<GraphicsImage> game_ui_statusbar;
std::shared_ptr<GraphicsImage> game_ui_rightframe;
std::shared_ptr<GraphicsImage> game_ui_topframe;
std::shared_ptr<GraphicsImage> game_ui_leftframe;
std::shared_ptr<GraphicsImage> game_ui_bottomframe;

std::shared_ptr<GraphicsImage> game_ui_monster_hp_green;
std::shared_ptr<GraphicsImage> game_ui_monster_hp_yellow;
std::shared_ptr<GraphicsImage> game_ui_monster_hp_red;
std::shared_ptr<GraphicsImage> game_ui_monster_hp_background;
std::shared_ptr<GraphicsImage> game_ui_monster_hp_border_left;
std::shared_ptr<GraphicsImage> game_ui_monster_hp_border_right;

std::shared_ptr<GraphicsImage> game_ui_minimap_frame;   // 5079D8
std::shared_ptr<GraphicsImage> game_ui_minimap_compass; // 5079B4
std::array<std::shared_ptr<GraphicsImage>, 8> game_ui_minimap_dirs;

std::shared_ptr<GraphicsImage> game_ui_menu_quit;
std::shared_ptr<GraphicsImage> game_ui_menu_resume;
std::shared_ptr<GraphicsImage> game_ui_menu_controls;
std::shared_ptr<GraphicsImage> game_ui_menu_save;
std::shared_ptr<GraphicsImage> game_ui_menu_load;
std::shared_ptr<GraphicsImage> game_ui_menu_new;
std::shared_ptr<GraphicsImage> game_ui_menu_options;

std::shared_ptr<GraphicsImage> game_ui_tome_storyline;
std::shared_ptr<GraphicsImage> game_ui_tome_calendar;
std::shared_ptr<GraphicsImage> game_ui_tome_maps;
std::shared_ptr<GraphicsImage> game_ui_tome_autonotes;
std::shared_ptr<GraphicsImage> game_ui_tome_quests;

std::shared_ptr<GraphicsImage> game_ui_btn_rest;
std::shared_ptr<GraphicsImage> game_ui_btn_cast;
std::shared_ptr<GraphicsImage> game_ui_btn_zoomin;
std::shared_ptr<GraphicsImage> game_ui_btn_zoomout;
std::shared_ptr<GraphicsImage> game_ui_btn_quickref;
std::shared_ptr<GraphicsImage> game_ui_btn_settings;

std::shared_ptr<GraphicsImage> game_ui_menu_options_video_background;
std::shared_ptr<GraphicsImage> game_ui_menu_options_video_bloodsplats;
std::shared_ptr<GraphicsImage> game_ui_menu_options_video_coloredlights;
std::shared_ptr<GraphicsImage> game_ui_menu_options_video_tinting;
std::array<std::shared_ptr<GraphicsImage>, 10> game_ui_menu_options_video_gamma_positions;
std::array<std::shared_ptr<GraphicsImage>, 5> game_ui_options_controls;

std::shared_ptr<GraphicsImage> game_ui_evtnpc; // 50795C

std::array<std::array<std::shared_ptr<GraphicsImage>, 56>, PartyMembers::CAPACITY> game_ui_player_faces;
std::array<std::shared_ptr<GraphicsImage>, PartyMembers::CAPACITY> game_ui_player_face_eradicated;
std::array<std::shared_ptr<GraphicsImage>, PartyMembers::CAPACITY> game_ui_player_face_dead;

std::shared_ptr<GraphicsImage> game_ui_player_selection_frame; // 50C98C
std::shared_ptr<GraphicsImage> game_ui_player_alert_yellow;    // 5079C8
std::shared_ptr<GraphicsImage> game_ui_player_alert_red;       // 5079CC
std::shared_ptr<GraphicsImage> game_ui_player_alert_green;     // 5079D0

std::shared_ptr<GraphicsImage> game_ui_bar_red;
std::shared_ptr<GraphicsImage> game_ui_bar_yellow;
std::shared_ptr<GraphicsImage> game_ui_bar_green;
std::shared_ptr<GraphicsImage> game_ui_bar_blue;

std::shared_ptr<GraphicsImage> game_ui_playerbuff_pain_reflection;
std::shared_ptr<GraphicsImage> game_ui_playerbuff_hammerhands;
std::shared_ptr<GraphicsImage> game_ui_playerbuff_preservation;
std::shared_ptr<GraphicsImage> game_ui_playerbuff_bless;

int game_ui_wizardEye = -1;
int game_ui_torchLight = -1;

bool bFlashHistoryBook;
bool bFlashAutonotesBook;
bool bFlashQuestBook;

static bool bookFlashState = false;
static Time bookFlashTimer;

extern InputAction currently_selected_action_for_binding; // 506E68
extern std::unordered_set<InputAction> key_map_conflicted; // 506E6C
extern std::unordered_map<InputAction, PlatformKey> curr_key_map;


GUIWindow_GameMenu::GUIWindow_GameMenu()
    : GUIWindow(WINDOW_GAME_MENU, {0, 0}, render->GetRenderDimensions()) {
    game_ui_menu_options = assets->getIcon("options");
    game_ui_menu_new = assets->getIcon("new1");
    game_ui_menu_load = assets->getIcon("load1");
    game_ui_menu_save = assets->getIcon("save1");
    game_ui_menu_controls = assets->getIcon("controls1");
    game_ui_menu_resume = assets->getIcon("resume1");
    game_ui_menu_quit = assets->getIcon("quit1");

    pBtn_NewGame = CreateButton("GameMenu_NewGame", {0x13u, 0x9Bu}, {0xD6u, 0x28u}, BUTTON_TYPE_NORMAL, 0,
        UIMSG_StartNewGame, 0, INPUT_ACTION_NEW_GAME, localization->str(LSTR_NEW_GAME), {game_ui_menu_new});
    pBtn_SaveGame = CreateButton("GameMenu_SaveGame", {0x13u, 0xD1u}, {0xD6u, 0x28u}, BUTTON_TYPE_NORMAL, 0,
        UIMSG_Game_OpenSaveGameDialog, 0, INPUT_ACTION_SAVE_GAME, localization->str(LSTR_SAVE_GAME), {game_ui_menu_save});
    pBtn_LoadGame = CreateButton("GameMenu_LoadGame", {19, 263}, {0xD6u, 0x28u}, BUTTON_TYPE_NORMAL, 0,
        UIMSG_Game_OpenLoadGameDialog, 0, INPUT_ACTION_LOAD_GAME, localization->str(LSTR_LOAD_GAME), {game_ui_menu_load});
    pBtn_GameControls = CreateButton("GameMenu_Controls", {241, 155}, {214, 40}, BUTTON_TYPE_NORMAL, 0,
        UIMSG_Game_OpenOptionsDialog, 0, INPUT_ACTION_OPEN_OPTIONS, localization->str(LSTR_SOUND_KEYBOARD_GAME_OPTIONS), {game_ui_menu_controls});
    pBtn_QuitGame = CreateButton("GameMenu_Quit", {241, 209}, {214, 40}, BUTTON_TYPE_NORMAL, 0,
        UIMSG_Quit, 0, INPUT_ACTION_EXIT_GAME, localization->str(LSTR_QUIT), {game_ui_menu_quit});
    pBtn_Resume = CreateButton("GameMenu_Resume", {241, 263}, {214, 40}, BUTTON_TYPE_NORMAL, 0,
        UIMSG_GameMenu_ReturnToGame, 0, INPUT_ACTION_BACK_TO_GAME, localization->str(LSTR_RETURN_TO_GAME), {game_ui_menu_resume});

    setKeyboardControlGroup(6, false, 0, 0);
}

void GUIWindow_GameMenu::Update() {
    // -----------------------------------
    // 004156F0 GUI_UpdateWindows --- part
    render->DrawQuad2D(game_ui_menu_options, pClassicPageRect.topLeft());
}

static std::shared_ptr<GraphicsImage> faceFramePortrait(int face, unsigned frame) {
    std::string name = fmt::format("{}{:02}", pPlayerPortraitsNames[face], frame + 1);
    if (face >= 25 && face <= 29 && !engine->resources()->hasIcon(name))
        name = fmt::format("{}{:02}", pPlayerPortraitsNames[playerFaceArtFallback(face)], frame + 1);
    return assets->getIcon(name);
}

static std::shared_ptr<GraphicsImage> faceDeadPortrait(int face) {
    if (face >= 25 && face <= 29) {
        std::string name = fmt::format("{}DEAD", pPlayerPortraitsNames[face]);
        if (engine->resources()->hasIcon(name))
            return assets->getIcon(name);
    }
    return assets->getIcon("DEAD");
}

static std::shared_ptr<GraphicsImage> faceEradicatedPortrait(int face) {
    if (face >= 25 && face <= 29) {
        std::string name = fmt::format("{}ERAD", pPlayerPortraitsNames[face]);
        if (engine->resources()->hasIcon(name))
            return assets->getIcon(name);
    }
    return assets->getIcon("ERADCATE");
}

static void loadPlayerPortraits(int slot, int face) {
    for (unsigned j = 0; j < 56; ++j)
        game_ui_player_faces[slot][j] = faceFramePortrait(face, j);
    game_ui_player_face_dead[slot] = faceDeadPortrait(face);
    game_ui_player_face_eradicated[slot] = faceEradicatedPortrait(face);
}

//----- (00491CB5) --------------------------------------------------------
void GameUI_LoadPlayerPortraitsAndVoices() {
    for (int i = 0; i < pParty->pCharacters.size(); ++i)
        loadPlayerPortraits(i, pParty->pCharacters[i].uCurrentFace);
    /*
        if (SoundSetAction[24][0])
        {
            for (unsigned i = 0; i < 4; ++i)
            {
                pSoundList->LoadSound(2 * (SoundSetAction[24][0] + 50 *
       pParty->pCharacters[i].uVoiceID) + 4998, 0); pSoundList->LoadSound(2 *
       (SoundSetAction[24][0] + 50 * pParty->pCharacters[i].uVoiceID) + 4999, 0);
            }
        }
    */
}

//----- (00491DE7) --------------------------------------------------------
void GameUI_ReloadPlayerPortraits(int player_id, int face_id) { // the transition from the zombies to the normal state
    loadPlayerPortraits(player_id, face_id);
}

//----- (00414D24) --------------------------------------------------------
static Color GameMenuUI_GetKeyBindingColor(InputAction action) {
    if (currently_selected_action_for_binding == action) {
        // TODO(pskelton): #time check tickcount usage here
        if (platform->tickCount() % 1000 < 500) {
            return ui_gamemenu_keys_key_selection_blink_color_1;
        } else {
            return ui_gamemenu_keys_key_selection_blink_color_2;
        }
    } else if (key_map_conflicted.contains(action)) {
        int intensity;

        int time = platform->tickCount() % 800;
        if (time < 400) {
            intensity = -70 + 70 * time / 400;
        } else {
            intensity = +70 - 70 * time / 800;
        }

        return Color(185 + intensity, 40 + intensity / 4, 40 + intensity / 4);
    }

    return ui_gamemenu_keys_key_default_color;
}

GUIWindow_GameKeyBindings::GUIWindow_GameKeyBindings()
    : GUIWindow(WINDOW_KEY_MAPPING_OPTIONS, {0, 0}, render->GetPresentDimensions()) {
    game_ui_options_controls[0] = assets->getIcon("optkb");
    game_ui_options_controls[1] = assets->getIcon("optkb_h");
    game_ui_options_controls[2] = assets->getIcon("resume1");
    game_ui_options_controls[3] = assets->getIcon("optkb_1");
    game_ui_options_controls[4] = assets->getIcon("optkb_2");

    CreateButton("KeyBinding_Return", {241, 302}, {214, 40}, BUTTON_TYPE_NORMAL, 0, UIMSG_Escape, 0);

    CreateButton({19, 302}, {108, 20}, BUTTON_TYPE_NORMAL, 0, UIMSG_SelectKeyPage1, 0);
    CreateButton({127, 302}, {108, 20}, BUTTON_TYPE_NORMAL, 0, UIMSG_SelectKeyPage2, 0);
    CreateButton("KeyBinding_Default", {127, 324}, {108, 20}, BUTTON_TYPE_NORMAL, 0, UIMSG_ResetKeyMapping, 0);
    CreateButton({19, 324}, {108, 20}, BUTTON_TYPE_NORMAL, 0, UIMSG_Game_OpenOptionsDialog, 0);

    CreateButton("KeyBinding_Key0", {129, 148}, {70, 19}, BUTTON_TYPE_NORMAL, 0, UIMSG_ChangeKeyButton, 0);
    CreateButton("KeyBinding_Key1", {129, 167}, {70, 19}, BUTTON_TYPE_NORMAL, 0, UIMSG_ChangeKeyButton, 1);
    CreateButton("KeyBinding_Key2", {129, 186}, {70, 19}, BUTTON_TYPE_NORMAL, 0, UIMSG_ChangeKeyButton, 2);
    CreateButton("KeyBinding_Key3", {129, 205}, {70, 19}, BUTTON_TYPE_NORMAL, 0, UIMSG_ChangeKeyButton, 3);
    CreateButton("KeyBinding_Key4", {129, 224}, {70, 19}, BUTTON_TYPE_NORMAL, 0, UIMSG_ChangeKeyButton, 4);
    CreateButton("KeyBinding_Key5", {129, 243}, {70, 19}, BUTTON_TYPE_NORMAL, 0, UIMSG_ChangeKeyButton, 5);
    CreateButton("KeyBinding_Key6", {129, 262}, {70, 19}, BUTTON_TYPE_NORMAL, 0, UIMSG_ChangeKeyButton, 6);

    CreateButton("KeyBinding_Key7", {350, 148}, {70, 19}, BUTTON_TYPE_NORMAL, 0, UIMSG_ChangeKeyButton, 7);
    CreateButton("KeyBinding_Key8", {350, 167}, {70, 19}, BUTTON_TYPE_NORMAL, 0, UIMSG_ChangeKeyButton, 8);
    CreateButton("KeyBinding_Key9", {350, 186}, {70, 19}, BUTTON_TYPE_NORMAL, 0, UIMSG_ChangeKeyButton, 9);
    CreateButton("KeyBinding_Key10", {350, 205}, {70, 19}, BUTTON_TYPE_NORMAL, 0, UIMSG_ChangeKeyButton, 10);
    CreateButton("KeyBinding_Key11", {350, 224}, {70, 19}, BUTTON_TYPE_NORMAL, 0, UIMSG_ChangeKeyButton, 11);
    CreateButton("KeyBinding_Key12", {350, 243}, {70, 19}, BUTTON_TYPE_NORMAL, 0, UIMSG_ChangeKeyButton, 12);
    CreateButton("KeyBinding_Key13", {350, 262}, {70, 19}, BUTTON_TYPE_NORMAL, 0, UIMSG_ChangeKeyButton, 13);

    currently_selected_action_for_binding = INPUT_ACTION_INVALID;
    KeyboardPageNum = 1;

    key_map_conflicted.clear();
    curr_key_map = keyboardActionMapping->currentKeybindings(KEYBINDINGS_CONFIGURABLE);
}

GUIWindow_GameKeyBindings::~GUIWindow_GameKeyBindings() {
    keyboardInputHandler->EndTextInput(this); // The page can be left while it waits for a new key.
    currently_selected_action_for_binding = INPUT_ACTION_INVALID;
}

//----- (004142D3) --------------------------------------------------------
void GUIWindow_GameKeyBindings::Update() {
    if (pGUIWindow_CurrentMenu->keyboard_input_status == WINDOW_INPUT_CONFIRMED) {
        InputAction action = currently_selected_action_for_binding;
        PlatformKey newKey = keyboardInputHandler->LastPressedKey();
        curr_key_map[action] = newKey;

        engine->_statusBar->clearAll();

        key_map_conflicted.clear();

        bool anyConflicts = false;
        for (auto x : curr_key_map) {
            for (auto y : curr_key_map) {
                if (x.first != y.first && x.second == y.second) {
                    key_map_conflicted.insert(x.first);
                    key_map_conflicted.insert(y.first);
                    anyConflicts = true;
                }
            }
        }

        if (anyConflicts) {
            engine->_statusBar->setEvent(LSTR_KEY_CONFLICT);
        } else {
            engine->_statusBar->clearAll();
        }

        keyboardInputHandler->EndTextInput();
        currently_selected_action_for_binding = INPUT_ACTION_INVALID;
    }
    render->DrawQuad2D(game_ui_options_controls[0], {8, 8}); // draw base texture

    int base_controls_offset = 0;
    if (KeyboardPageNum == 1) {
        render->DrawQuad2D(game_ui_options_controls[3], {19, 302});
    } else {
        base_controls_offset = 14;
        render->DrawQuad2D(game_ui_options_controls[4], {127, 302});
    }

    for (int i = 0; i < 7; ++i) {
        InputAction action1 = (InputAction)(base_controls_offset + i);
        DrawText(assets->pFontLucida.get(), {23, 142 + i * 21}, ui_gamemenu_keys_action_name_color, GetDisplayName(action1), pGUIWindow_CurrentMenu->frameRect);
        DrawText(assets->pFontLucida.get(), {127, 142 + i * 21}, GameMenuUI_GetKeyBindingColor(action1), GetDisplayName(curr_key_map[action1]), pGUIWindow_CurrentMenu->frameRect);

        int j = i + 7;
        InputAction action2 = (InputAction)(base_controls_offset + j);
        DrawText(assets->pFontLucida.get(), {247, 142 + i * 21}, ui_gamemenu_keys_action_name_color, GetDisplayName(action2), pGUIWindow_CurrentMenu->frameRect);
        DrawText(assets->pFontLucida.get(), {350, 142 + i * 21}, GameMenuUI_GetKeyBindingColor(action2), GetDisplayName(curr_key_map[action2]), pGUIWindow_CurrentMenu->frameRect);
    }
}

GUIWindow_GameVideoOptions::GUIWindow_GameVideoOptions()
    : GUIWindow(WINDOW_VIDEO_OPTIONS, {0, 0}, render->GetRenderDimensions()) {
    // -------------------------------------
    // GameMenuUI_OptionsVideo_Load --- part
    game_ui_menu_options_video_background = assets->getIcon("optvid");
    game_ui_menu_options_video_bloodsplats = assets->getIcon("opvdH-bs");
    game_ui_menu_options_video_coloredlights = assets->getIcon("opvdH-cl");
    game_ui_menu_options_video_tinting = assets->getIcon("opvdH-tn");

    game_ui_menu_options_video_gamma_positions[0] = assets->getIcon("convol10");
    game_ui_menu_options_video_gamma_positions[1] = assets->getIcon("convol20");
    game_ui_menu_options_video_gamma_positions[2] = assets->getIcon("convol30");
    game_ui_menu_options_video_gamma_positions[3] = assets->getIcon("convol40");
    game_ui_menu_options_video_gamma_positions[4] = assets->getIcon("convol50");
    game_ui_menu_options_video_gamma_positions[5] = assets->getIcon("convol60");
    game_ui_menu_options_video_gamma_positions[6] = assets->getIcon("convol70");
    game_ui_menu_options_video_gamma_positions[7] = assets->getIcon("convol80");
    game_ui_menu_options_video_gamma_positions[8] = assets->getIcon("convol90");
    game_ui_menu_options_video_gamma_positions[9] = assets->getIcon("convol00");
    // not_available_bloodsplats_texture_id =
    // pIcons_LOD->LoadTexture("opvdG-bs", TEXTURE_16BIT_PALETTE);
    // not_available_us_colored_lights_texture_id =
    // pIcons_LOD->LoadTexture("opvdG-cl", TEXTURE_16BIT_PALETTE);
    // not_available_tinting_texture_id = pIcons_LOD->LoadTexture("opvdG-tn",
    // TEXTURE_16BIT_PALETTE);

    CreateButton({0xF1u, 0x12Eu}, {0xD6u, 0x28u}, BUTTON_TYPE_NORMAL, 0, UIMSG_Escape, 0);

    // gamma buttons
    pBtn_SliderLeft = CreateButton({21, 161}, {17, 17}, BUTTON_TYPE_NORMAL, 0, UIMSG_ChangeGammaLevel, 4, INPUT_ACTION_INVALID, "", { options_menu_skin.uTextureID_ArrowLeft }); // -
    CreateButton({42, 160}, {170, 17}, BUTTON_TYPE_NORMAL, 0, UIMSG_ChangeGammaLevel, 0);
    pBtn_SliderRight = CreateButton({213, 161}, {17, 17}, BUTTON_TYPE_NORMAL, 0, UIMSG_ChangeGammaLevel, 5, INPUT_ACTION_INVALID, "", { options_menu_skin.uTextureID_ArrowRight }); // +

    // if ( render->pRenderD3D )
    {
        CreateButton({0x13u, 0x118u}, {0xD6u, 0x12u}, BUTTON_TYPE_NORMAL, 0, UIMSG_ToggleBloodsplats, 0);
        CreateButton({0x13u, 0x12Eu}, {0xD6u, 0x12u}, BUTTON_TYPE_NORMAL, 0, UIMSG_ToggleColoredLights, 0);
        CreateButton({0x13u, 0x144u}, {0xD6u, 0x12u}, BUTTON_TYPE_NORMAL, 0, UIMSG_ToggleTint, 0);
    }

    // update gamma preview
    gamma_preview_image = GraphicsImage::Create(render->MakeViewportScreenshot(155, 117));
}

//----- (00414D9A) --------------------------------------------------------
void GUIWindow_GameVideoOptions::Update() {
    // -----------------------------------
    // 004156F0 GUI_UpdateWindows --- part
    int gammalevel = engine->config->graphics.Gamma.value();

    render->DrawQuad2D(game_ui_menu_options_video_background, {8, 8}); // draw base texture
    // if ( !render->bWindowMode && render->IsGammaSupported() )
    {
        render->DrawQuad2D(game_ui_menu_options_video_gamma_positions[gammalevel], {17 * gammalevel + 42, 162});

        if (gamma_preview_image)
            render->DrawQuad2D(gamma_preview_image, {274, 169});

        Recti msg_window(22, 190, 211, 79);
        DrawTitleText(
            assets->pFontSmallnum.get(), 0, 0, ui_gamemenu_video_gamma_title_color,
            localization->str(LSTR_GAMMA_CONTROLS_THE_RELATIVE_BRIGHTNESS), 3, msg_window
        );
    }

    if (engine->config->graphics.BloodSplats.value())
        render->DrawQuad2D(game_ui_menu_options_video_bloodsplats, {20, 281});
    if (engine->config->graphics.ColoredLights.value())
        render->DrawQuad2D(game_ui_menu_options_video_coloredlights, {20, 303});
    if (engine->config->graphics.Tinting.value())
        render->DrawQuad2D(game_ui_menu_options_video_tinting, {20, 325});
}

OptionsMenuSkin options_menu_skin; // 507C60

GUIWindow_GameOptions::GUIWindow_GameOptions()
    : GUIWindow(WINDOW_GAME_OPTIONS, {0, 0}, render->GetRenderDimensions()) {
    options_menu_skin.uTextureID_Background = assets->getIcon("ControlBG");
    options_menu_skin.uTextureID_TurnSpeed[2] = assets->getIcon("con_16x");
    options_menu_skin.uTextureID_TurnSpeed[1] = assets->getIcon("con_32x");
    options_menu_skin.uTextureID_TurnSpeed[0] = assets->getIcon("con_Smoo");
    options_menu_skin.uTextureID_ArrowLeft = assets->getIcon("con_ArrL");
    options_menu_skin.uTextureID_ArrowRight = assets->getIcon("con_ArrR");
    options_menu_skin.uTextureID_SoundLevels[0] = assets->getIcon("convol10");
    options_menu_skin.uTextureID_SoundLevels[1] = assets->getIcon("convol20");
    options_menu_skin.uTextureID_SoundLevels[2] = assets->getIcon("convol30");
    options_menu_skin.uTextureID_SoundLevels[3] = assets->getIcon("convol40");
    options_menu_skin.uTextureID_SoundLevels[4] = assets->getIcon("convol50");
    options_menu_skin.uTextureID_SoundLevels[5] = assets->getIcon("convol60");
    options_menu_skin.uTextureID_SoundLevels[6] = assets->getIcon("convol70");
    options_menu_skin.uTextureID_SoundLevels[7] = assets->getIcon("convol80");
    options_menu_skin.uTextureID_SoundLevels[8] = assets->getIcon("convol90");
    options_menu_skin.uTextureID_SoundLevels[9] = assets->getIcon("convol00");
    options_menu_skin.uTextureID_FlipOnExit = assets->getIcon("option04");
    options_menu_skin.uTextureID_AlwaysRun = assets->getIcon("option03");
    options_menu_skin.uTextureID_ShowDamage = assets->getIcon("option02");
    options_menu_skin.uTextureID_WalkSound = assets->getIcon("option01");

    CreateButton({22, 270}, options_menu_skin.uTextureID_TurnSpeed[2]->size(), BUTTON_TYPE_NORMAL, 0,
                 UIMSG_SetTurnSpeed, 0x80);
    CreateButton({93, 270}, options_menu_skin.uTextureID_TurnSpeed[1]->size(), BUTTON_TYPE_NORMAL, 0,
                 UIMSG_SetTurnSpeed, 0x40u);
    CreateButton({164, 270}, options_menu_skin.uTextureID_TurnSpeed[0]->size(), BUTTON_TYPE_NORMAL, 0,
                 UIMSG_SetTurnSpeed, 0);

    CreateButton({20, 303}, options_menu_skin.uTextureID_WalkSound->size(), BUTTON_TYPE_NORMAL, 0,
                 UIMSG_ToggleWalkSound, 0);
    CreateButton({128, 303}, options_menu_skin.uTextureID_ShowDamage->size(), BUTTON_TYPE_NORMAL, 0,
                 UIMSG_ToggleShowDamage, 0);
    CreateButton({20, 325}, options_menu_skin.uTextureID_AlwaysRun->size(), BUTTON_TYPE_NORMAL, 0,
                 UIMSG_ToggleAlwaysRun, 0);
    CreateButton({128, 325}, options_menu_skin.uTextureID_FlipOnExit->size(), BUTTON_TYPE_NORMAL, 0,
                 UIMSG_ToggleFlipOnExit, 0);

    pBtn_SliderLeft = CreateButton({243, 162}, {16, 16}, BUTTON_TYPE_NORMAL, 0, UIMSG_ChangeSoundVolume, 4, INPUT_ACTION_INVALID, "",
        {options_menu_skin.uTextureID_ArrowLeft});
    pBtn_SliderRight = CreateButton({435, 162}, {16, 16}, BUTTON_TYPE_NORMAL, 0, UIMSG_ChangeSoundVolume, 5, INPUT_ACTION_INVALID, "",
        {options_menu_skin.uTextureID_ArrowRight});
    CreateButton({263, 162}, {172, 17}, BUTTON_TYPE_NORMAL, 0, UIMSG_ChangeSoundVolume, 0);

    pBtn_SliderLeft = CreateButton({243, 216}, {16, 16}, BUTTON_TYPE_NORMAL, 0, UIMSG_ChangeMusicVolume, 4, INPUT_ACTION_INVALID, "",
        {options_menu_skin.uTextureID_ArrowLeft});
    pBtn_SliderRight = CreateButton({435, 216}, {16, 16}, BUTTON_TYPE_NORMAL, 0, UIMSG_ChangeMusicVolume, 5, INPUT_ACTION_INVALID, "",
        {options_menu_skin.uTextureID_ArrowRight});
    CreateButton({263, 216}, {172, 17}, BUTTON_TYPE_NORMAL, 0, UIMSG_ChangeMusicVolume, 0);

    pBtn_SliderLeft = CreateButton({243, 270}, {16, 16}, BUTTON_TYPE_NORMAL, 0, UIMSG_ChangeVoiceVolume, 4, INPUT_ACTION_INVALID, "",
        {options_menu_skin.uTextureID_ArrowLeft});
    pBtn_SliderRight = CreateButton({435, 270}, {16, 16}, BUTTON_TYPE_NORMAL, 0, UIMSG_ChangeVoiceVolume, 5, INPUT_ACTION_INVALID, "",
        {options_menu_skin.uTextureID_ArrowRight});
    CreateButton({263, 270}, {172, 17}, BUTTON_TYPE_NORMAL, 0, UIMSG_ChangeVoiceVolume, 0);

    CreateButton({241, 302}, {214, 40}, BUTTON_TYPE_NORMAL, 0, UIMSG_Escape, 0, INPUT_ACTION_INVALID, localization->str(LSTR_RETURN_TO_GAME));
    CreateButton("GameOptions_KeyBindings", {19, 140}, {214, 40}, BUTTON_TYPE_NORMAL, 0, UIMSG_OpenKeyMappingOptions, 0, INPUT_ACTION_PASS);
    CreateButton({19, 194}, {214, 40}, BUTTON_TYPE_NORMAL, 0, UIMSG_OpenVideoOptions, 0, INPUT_ACTION_OPEN_OPTIONS);
}

void GUIWindow_GameOptions::Update() {
    render->DrawQuad2D(game_ui_menu_options, {8, 8});
    render->DrawQuad2D(options_menu_skin.uTextureID_Background, {8, 132});

    switch ((int) engine->config->settings.TurnSpeed.value()) {
        case 64:
            render->DrawQuad2D(options_menu_skin.uTextureID_TurnSpeed[1], {BtnTurnCoord[1], 270});
            break;
        case 128:
            render->DrawQuad2D(options_menu_skin.uTextureID_TurnSpeed[2], {BtnTurnCoord[2], 270});
            break;
        default:
            render->DrawQuad2D(options_menu_skin.uTextureID_TurnSpeed[0], {BtnTurnCoord[0], 270});
            break;
    }

    if (engine->config->settings.WalkSound.value())
        render->DrawQuad2D(options_menu_skin.uTextureID_WalkSound, {20, 303});
    if (engine->config->settings.ShowHits.value())
        render->DrawQuad2D(options_menu_skin.uTextureID_ShowDamage, {128, 303});
    if (engine->config->settings.FlipOnExit.value())
        render->DrawQuad2D(options_menu_skin.uTextureID_FlipOnExit, {128, 325});
    if (engine->config->settings.AlwaysRun.value())
        render->DrawQuad2D(options_menu_skin.uTextureID_AlwaysRun, {20, 325});

    render->DrawQuad2D(options_menu_skin.uTextureID_SoundLevels[engine->config->settings.SoundLevel.value()],
        {265 + 17 * engine->config->settings.SoundLevel.value(), 162});
    render->DrawQuad2D(options_menu_skin.uTextureID_SoundLevels[engine->config->settings.MusicLevel.value()],
        {265 + 17 * engine->config->settings.MusicLevel.value(), 216});
    render->DrawQuad2D(options_menu_skin.uTextureID_SoundLevels[engine->config->settings.VoiceLevel.value()],
        {265 + 17 * engine->config->settings.VoiceLevel.value(), 270});
}

void GameUI_OnPlayerPortraitLeftClick(int uPlayerID) {
    Character *player = &pParty->pCharacters[uPlayerID];
    if (pParty->pPickedItem.itemId != ITEM_NULL) {
        if (std::optional<Pointi> pos = player->inventory.findSpace(pParty->pPickedItem)) {
            player->inventory.add(*pos, pParty->takeHoldingItem());
            return;
        }

        engine->_statusBar->setEvent(LSTR_PACK_IS_FULL);
        if (player->CanAct()) {
            player->playReaction(SPEECH_NO_ROOM);
        } else {
            pAudioPlayer->playUISound(SOUND_error);
        }
    }

    if (current_screen_type == SCREEN_GAME) {
        if (pParty->hasActiveCharacter()) {
            if (pParty->activeCharacterIndex() != uPlayerID) {
                if (player->timeToRecovery || !player->CanAct())
                    return;

                pParty->setActiveCharacterIndex(uPlayerID);
                return;
            }
            pGUIWindow_CurrentMenu = std::make_unique<GUIWindow_CharacterRecord>(SCREEN_CHARACTERS);
            return;
        }
        return;
    }

    if (current_screen_type == SCREEN_SPELL_BOOK)
        return;

    if (current_screen_type == SCREEN_CHEST) {
        if (pParty->activeCharacterIndex() == uPlayerID) {
            current_character_screen_window = WINDOW_CHARACTER_INVENTORY;
            current_screen_type = SCREEN_CHEST_INVENTORY;
            return;
        }
        if (player->timeToRecovery)
            return;
        pParty->setActiveCharacterIndex(uPlayerID);
        return;
    }
    if (current_screen_type != SCREEN_HOUSE) {
        if (current_screen_type == SCREEN_SHOP_INVENTORY || current_screen_type == SCREEN_CHEST_INVENTORY) {
            pParty->setActiveCharacterIndex(uPlayerID);
            return;
        }
        if (current_screen_type != SCREEN_CHEST_INVENTORY) {
            pParty->setActiveCharacterIndex(uPlayerID);
            return;
        }
        if (pParty->activeCharacterIndex() == uPlayerID) {
            current_character_screen_window = WINDOW_CHARACTER_INVENTORY;
            current_screen_type = SCREEN_CHEST_INVENTORY;
            pParty->setActiveCharacterIndex(uPlayerID);
            return;
        }
        if (player->timeToRecovery)
            return;
        pParty->setActiveCharacterIndex(uPlayerID);
        return;
    }
    if (window_SpeakInHouse->keyboard_input_status == WINDOW_INPUT_IN_PROGRESS)
        return;

    if (pParty->activeCharacterIndex() != uPlayerID) {
        pParty->setActiveCharacterIndex(uPlayerID);
        return;
    }

    if (window_SpeakInHouse->currentDialogue() == DIALOGUE_SHOP_BUY_STANDARD ||
        window_SpeakInHouse->currentDialogue() == DIALOGUE_SHOP_BUY_SPECIAL) {
        current_character_screen_window = WINDOW_CHARACTER_INVENTORY;
        pGUIWindow_CurrentMenu = std::make_unique<GUIWindow_CharacterRecord>(SCREEN_SHOP_INVENTORY);
        return;
    }
}

static bool isFullscreenGameplay() {
    return render->isFullscreenHud() && current_screen_type == SCREEN_GAME;
}

static int hudFollowerCount() {
    if (!engine || isHirelingsBlockedOnMap(engine->_currentLoadedMapId))
        return 0;
    FlatHirelings hirelings;
    hirelings.Prepare();
    return hirelings.Size();
}

static HudInternalScreen hudInternalScreenForCurrentScreen() {
    switch (current_screen_type) {
    case SCREEN_BOOKS:
        return HudInternalScreen::HUD_INTERNAL_SCREEN_BOOK;
    case SCREEN_NPC_DIALOGUE:
    case SCREEN_HOUSE:
    case SCREEN_CHARACTERS:
    case SCREEN_SHOP_INVENTORY:
    case SCREEN_CHANGE_LOCATION:
    case SCREEN_INPUT_BLV:
    case SCREEN_CASTING:
        return HudInternalScreen::HUD_INTERNAL_SCREEN_RIGHT_PANEL;
    default:
        return HudInternalScreen::HUD_INTERNAL_SCREEN_NONE;
    }
}

HudLayout currentHudLayout(bool forceStatusVisible) {
    HudLayoutInput input;
    input.windowSize = render->GetPresentDimensions();
    input.partyMemberCount = pParty ? pParty->pCharacters.size() : 0;
    input.followerCount = pParty ? hudFollowerCount() : 0;
    input.screen = hudInternalScreenForCurrentScreen();

    HudPanelVisibility stored;
    if (engine && engine->config) {
        stored.status = engine->config->graphics.HudShowStatus.value();
        stored.followers = engine->config->graphics.HudShowFollowers.value();
        stored.library = engine->config->graphics.HudShowLibrary.value();
        stored.minimap = engine->config->graphics.HudShowMinimap.value();
    }

    // A hidden status panel comes back only while a spell asks for a target or an internal screen needs it.
    // The caller passes forceStatusVisible when it builds the layout at the moment a targeted spell is created,
    // before the targeted spell window exists.
    const bool needsStatus = forceStatusVisible || pGUIWindow_CastTargetedSpell != nullptr ||
        input.screen != HudInternalScreen::HUD_INTERNAL_SCREEN_NONE;
    input.visible = effectiveHudPanelVisibility(stored, needsStatus);
    return HudLayout(input);
}

static HudSkin &gameHudSkin() {
    static HudSkin skin;
    static HudSkinSource *boundSource = nullptr;
    HudSkinSource *source = engine ? engine->hudSkinSource() : nullptr;
    if (source != boundSource) {
        boundSource = source;
        skin.setSource(source);
    }
    return skin;
}

static StatusPanel &gameStatusPanel() {
    static StatusPanel panel(gameHudSkin());
    return panel;
}

static FollowersPanel &gameFollowersPanel() {
    static FollowersPanel panel(gameHudSkin());
    return panel;
}

static LibraryPanel &gameLibraryPanel() {
    static LibraryPanel panel(gameHudSkin());
    return panel;
}

static MinimapPanel &gameMinimapPanel() {
    static MinimapPanel panel(gameHudSkin());
    return panel;
}

class HudPanelDrawTarget final : public HudDrawTarget {
 public:
    virtual void drawImage(const RgbaImage &image, const Recti &srcRect, const Recti &dstRect, Color tint) override {
        render->DrawPanelImage(image, srcRect, dstRect, tint);
    }

    virtual void fillRect(const Recti &rect, Color color) override {
        render->FillPanelRect(rect, color);
    }
};

static HudPiece statusRingPiece(int index) {
    bool ready = false;
    if (pParty->bTurnBasedModeOn) {
        if (pTurnEngine->turn_stage != TE_WAIT && !pTurnEngine->pQueue.empty() &&
            pTurnEngine->pQueue[0].uPackedID.type() == OBJECT_Character) {
            for (const TurnBased_QueueElem &element : pTurnEngine->pQueue) {
                if (element.uPackedID.type() != OBJECT_Character)
                    break;
                if (element.uPackedID.id() == index) {
                    ready = true;
                    break;
                }
            }
        }
    } else {
        const Character &character = pParty->pCharacters[index];
        ready = character.CanAct() && !character.timeToRecovery;
    }

    if (!ready)
        return HudPiece::HUD_PIECE_STATUS_SLOT_ANEL_NEUTRO;
    if (pParty->GetRedAlert())
        return HudPiece::HUD_PIECE_STATUS_SLOT_ANEL_VERMELHO;
    if (pParty->GetYellowAlert())
        return HudPiece::HUD_PIECE_STATUS_SLOT_ANEL_AMARELO;
    return HudPiece::HUD_PIECE_STATUS_SLOT_ANEL_VERDE;
}

static const std::shared_ptr<GraphicsImage> &statusPortraitFrame(int index) {
    Character *player = &pParty->pCharacters[index];
    if (player->IsEradicated())
        return game_ui_player_face_eradicated[index];
    if (player->IsDead())
        return game_ui_player_face_dead[index];

    int faceTextureIndex = 1;
    if (player->portrait == PORTRAIT_TALK) {
        faceTextureIndex = player->talkAnimation.currentFrameIndex();
    } else {
        faceTextureIndex = pPortraitFrameTable->animationFrameIndex(pPortraitFrameTable->animationId(player->portrait),
                                                                    player->portraitTimePassed);
    }
    player->portraitImageIndex = faceTextureIndex - 1;
    return game_ui_player_faces[index][player->portraitImageIndex];
}

static StatusSlotView buildStatusSlotView(int index) {
    StatusSlotView view;
    const Character &player = pParty->pCharacters[index];

    const std::shared_ptr<GraphicsImage> &portrait = statusPortraitFrame(index);
    if (portrait) {
        RgbaImage &rgba = portrait->rgba();
        if (rgba.width() > 0 && rgba.height() > 0)
            view.portrait = &rgba;
    }
    view.portraitTint = pParty->pPartyBuffs[PARTY_BUFF_INVISIBILITY].Active() ? colorTable.MediumGrey : Color(255, 255, 255);
    view.ring = statusRingPiece(index);
    view.selected = pParty->hasActiveCharacter() && pParty->activeCharacterIndex() == index;

    const int maxHealth = player.GetMaxHealth();
    if (player.health > 0 && maxHealth > 0) {
        double ratio = static_cast<double>(player.health) / maxHealth;
        if (ratio > 1.0)
            ratio = 1.0;
        view.healthFraction = static_cast<float>(ratio);
        if (ratio > 0.5)
            view.healthBar = HudPiece::HUD_PIECE_STATUS_BARRA_VIDA_VERDE;
        else if (ratio > 0.25)
            view.healthBar = HudPiece::HUD_PIECE_STATUS_BARRA_VIDA_AMARELA;
        else
            view.healthBar = HudPiece::HUD_PIECE_STATUS_BARRA_VIDA_VERMELHA;
    }

    const int maxMana = player.GetMaxMana();
    if (player.mana > 0 && maxMana > 0) {
        double ratio = static_cast<double>(player.mana) / maxMana;
        if (ratio > 1.0)
            ratio = 1.0;
        view.manaFraction = static_cast<float>(ratio);
    }

    view.effects = {{
        player.pCharacterBuffs[CHARACTER_BUFF_BLESS].Active(),
        player.pCharacterBuffs[CHARACTER_BUFF_PRESERVATION].Active(),
        player.pCharacterBuffs[CHARACTER_BUFF_HAMMERHANDS].Active(),
        player.pCharacterBuffs[CHARACTER_BUFF_PAIN_REFLECTION].Active(),
    }};
    return view;
}

void GameUI_DrawStatusPanel() {
    if (!isFullscreenGameplay())
        return;

    const int count = pParty->pCharacters.size();
    if (count <= 0)
        return;

    HudLayout layout = currentHudLayout();
    std::array<StatusSlotView, PartyMembers::CAPACITY> views = {};
    for (int i = 0; i < count; ++i)
        views[i] = buildStatusSlotView(i);

    render->BeginPanelLayer();
    HudPanelDrawTarget target;
    gameStatusPanel().draw(layout, std::span<const StatusSlotView>(views.data(), count), target);
    render->EndPanelLayer();
}

int GameUI_StatusSlotAt(Pointi logical) {
    if (!render || !render->isFullscreenHud() || current_screen_type != SCREEN_GAME)
        return -1;
    HudLayout layout = currentHudLayout();
    return StatusPanel::slotAt(layout, logical);
}

Recti GameUI_StatusPortraitRect(int characterIndex) {
    HudLayout layout = currentHudLayout();
    return layout.statusPortrait(characterIndex).logical;
}

Recti GameUI_TurnOverlayAnchor() {
    HudLayout layout = currentHudLayout();
    if (pParty->hasActiveCharacter()) {
        Recti portrait = layout.statusPortrait(pParty->activeCharacterIndex()).logical;
        if (!portrait.isEmpty())
            return portrait;
    }
    return layout.panel(HudPanel::HUD_PANEL_STATUS).logical;
}

static void updateBookFlashState() {
    if (bookFlashTimer > pParty->GetPlayingTime())
        bookFlashTimer = {};

    if (pParty->GetPlayingTime() - bookFlashTimer > 128_ticks) {
        bookFlashTimer = pParty->GetPlayingTime();
        bookFlashState = !bookFlashState;
    }
}

//----- (0041AD6E) --------------------------------------------------------
void GameUI_DrawRightPanelItems() {
    if (isFullscreenGameplay())
        return;
    updateBookFlashState();

    if (bookFlashState && current_screen_type != SCREEN_REST) {
        if (bFlashQuestBook)
            render->DrawQuad2D(game_ui_tome_quests, {493, 355});
        if (bFlashAutonotesBook)
            render->DrawQuad2D(game_ui_tome_autonotes, {527, 353});
        if (bFlashHistoryBook)
            render->DrawQuad2D(game_ui_tome_storyline, {600, 361});
    }

    if (current_screen_type ==  SCREEN_BOOKS) {
        if (pGUIWindow_CurrentMenu->eWindowType == WINDOW_QUEST_BOOK)
            render->DrawQuad2D(game_ui_tome_quests, {493, 355});
        if (pGUIWindow_CurrentMenu->eWindowType == WINDOW_AUTONOTES_BOOK)
            render->DrawQuad2D(game_ui_tome_autonotes, {527, 353});
        if (pGUIWindow_CurrentMenu->eWindowType == WINDOW_JOURNAL_BOOK)
            render->DrawQuad2D(game_ui_tome_storyline, {600, 361});
        if (pGUIWindow_CurrentMenu->eWindowType == WINDOW_MAPS_BOOK)
            render->DrawQuad2D(game_ui_tome_maps, {546, 353});
        if (pGUIWindow_CurrentMenu->eWindowType == WINDOW_CALENDAR_BOOK)
            render->DrawQuad2D(game_ui_tome_calendar, {570, 353});
    }
}

static std::string toCompactString(int value) {
    std::string result = value < 1000000 ? fmt::format("{}", value) : fmt::format("{:.4g}M", value * 1e-6);
    assert(result.size() <= 6);
    return result;
}

//----- (0041AEBB) --------------------------------------------------------
void GameUI_DrawFoodAndGold() {
    if (render->isFullscreenHud())
        return;

    int text_y;

    if (uGameState != GAME_STATE_FINAL_WINDOW) {
        text_y = _44100D_should_alter_right_panel() != 0 ? 381 : 322;

        GUIWindow::DrawText(assets->pFontSmallnum.get(), {0, text_y}, uGameUIFontMain, fmt::format("\r087{}", toCompactString(pParty->GetFood())), pPrimaryWindow->frameRect, 0, uGameUIFontShadow);
        GUIWindow::DrawText(assets->pFontSmallnum.get(), {0, text_y}, uGameUIFontMain, fmt::format("\r028{}", toCompactString(pParty->GetGold())), pPrimaryWindow->frameRect, 0, uGameUIFontShadow);
        // force to render all queued text now so it wont be delayed and drawn over things it isn't supposed to, like item in hand or nuklear
        render->EndTextNew();
    }
}

struct LibraryBookEntry {
    UIMessageType message;
    WindowType windowType;
    LstrId label;
};

struct LibraryActionEntry {
    UIMessageType message;
    LstrId label;
};

static constexpr std::array<LibraryBookEntry, LibraryPanel::BOOK_COUNT> libraryBookEntries = {{
    {UIMSG_OpenQuestBook, WINDOW_QUEST_BOOK, LSTR_CURRENT_QUESTS},
    {UIMSG_OpenAutonotes, WINDOW_AUTONOTES_BOOK, LSTR_AUTO_NOTES},
    {UIMSG_OpenMapBook, WINDOW_MAPS_BOOK, LSTR_MAPS},
    {UIMSG_OpenCalendar, WINDOW_CALENDAR_BOOK, LSTR_CALENDAR},
    {UIMSG_OpenHistoryBook, WINDOW_JOURNAL_BOOK, LSTR_HISTORY},
}};

static constexpr std::array<LibraryActionEntry, LibraryPanel::ACTION_COUNT> libraryActionEntries = {{
    {UIMSG_SpellBookWindow, LSTR_CAST_SPELL},
    {UIMSG_RestWindow, LSTR_REST},
    {UIMSG_QuickReference, LSTR_QUICK_REFERENCE},
    {UIMSG_GameMenuButton, LSTR_GAME_OPTIONS},
}};

static bool isOverInternalScreenControl(Pointi logical) {
    for (GUIWindow *window : lWindowList) {
        if (window == pPrimaryWindow.get())
            continue;

        for (GUIButton *button : window->vButtons) {
            if (button->uButtonType == BUTTON_TYPE_CHARACTER) {
                if (button->containsOval(logical))
                    return true;
            } else if (button->Contains(logical)) {
                return true;
            }
        }
    }
    return false;
}

static void scrollHirelings(int direction) {
    FlatHirelings hirelings;
    hirelings.Prepare();
    const int maxScroll = std::max(0, static_cast<int>(hirelings.Size()) - 2);
    const int next = std::clamp(pParty->hirelingScrollPosition + direction, 0, maxScroll);
    if (next == pParty->hirelingScrollPosition)
        return;

    pParty->hirelingScrollPosition = next;
    pAudioPlayer->playUISound(SOUND_StartMainChoice02);
}

static void drawLibraryValue(const HudPieceRects &rect, std::string_view text) {
    if (rect.logical.isEmpty())
        return;

    const Recti logical = render->logicalRect();
    const Recti frame(Pointi(), logical.size());
    GUIWindow::DrawText(assets->pFontSmallnum.get(), rect.logical.topLeft(), hudPalette.Ivory, text, frame,
                        logical.y + logical.h, colorTable.Black);
}

bool GameUI_HudPanelsActive() {
    if (!render || !render->isFullscreenHud() || !pParty)
        return false;

    switch (current_screen_type) {
    case SCREEN_MENU:
    case SCREEN_OPTIONS:
    case SCREEN_SAVEGAME:
    case SCREEN_LOADGAME:
    case SCREEN_VIDEO_OPTIONS:
    case SCREEN_KEYBOARD_OPTIONS:
    case SCREEN_PARTY_CREATION:
    case SCREEN_VIDEO:
        return false;
    default:
        return true;
    }
}

void GameUI_DrawRightColumn() {
    if (!GameUI_HudPanelsActive())
        return;

    updateBookFlashState();

    HudLayout layout = currentHudLayout();
    const HudPieceRects followersArea = layout.panel(HudPanel::HUD_PANEL_FOLLOWERS);
    const HudPieceRects libraryArea = layout.panel(HudPanel::HUD_PANEL_LIBRARY);
    if (followersArea.art.isEmpty() && libraryArea.art.isEmpty())
        return;

    const Pointi mouseLogical = mouse->position();
    const FollowerHit followerHover = FollowersPanel::hitTest(layout, mouseLogical);
    const LibraryHit libraryHover = LibraryPanel::hitTest(layout, mouseLogical);

    std::array<FollowerSlotView, 2> followerViews = {};
    std::array<std::shared_ptr<GraphicsImage>, 2> portraitImages;
    std::array<std::shared_ptr<GraphicsImage>, 2> sacrificeImages;
    FlatHirelings hirelings;
    hirelings.Prepare();
    const int scroll = pParty->hirelingScrollPosition;
    const int followerCount = layout.followerPortraitCount();
    for (int i = 0; i < followerCount; ++i) {
        const int index = scroll + i;
        if (index >= static_cast<int>(hirelings.Size()))
            continue;

        NPCData *npc = hirelings.Get(index);
        portraitImages[i] = assets->getIcon(fmt::format("NPC{:03}", npc->portraitId));
        if (portraitImages[i])
            followerViews[i].portrait = &portraitImages[i]->rgba();

        if (!hirelings.IsFollower(index)) {
            NPCSacrificeStatus *sacrifice = hirelings.GetSacrificeStatus(index);
            if (sacrifice && sacrifice->inProgress) {
                sacrificeImages[i] = pIconsFrameTable->animationFrame(
                    pIconsFrameTable->animationId("spell96"), sacrifice->elapsedTime);
                if (sacrificeImages[i])
                    followerViews[i].sacrificeFrame = &sacrificeImages[i]->rgba();
            }
        }

        const bool inConversation = current_screen_type == SCREEN_NPC_DIALOGUE && speakingNpcId < 0 &&
            -speakingNpcId - 1 == index;
        followerViews[i].highlighted = inConversation ||
            (followerHover.kind == FollowerHitKind::FOLLOWER_HIT_PORTRAIT && followerHover.slot == i);
    }

    const int maxScroll = std::max(0, static_cast<int>(hirelings.Size()) - 2);
    FollowerArrowView up;
    up.enabled = scroll > 0;
    up.highlighted = up.enabled && followerHover.kind == FollowerHitKind::FOLLOWER_HIT_ARROW_UP;
    FollowerArrowView down;
    down.enabled = scroll < maxScroll;
    down.highlighted = down.enabled && followerHover.kind == FollowerHitKind::FOLLOWER_HIT_ARROW_DOWN;

    std::array<LibraryBookView, LibraryPanel::BOOK_COUNT> bookViews = {};
    const bool booksScreen = current_screen_type == SCREEN_BOOKS && pGUIWindow_CurrentMenu;
    const bool flashOn = bookFlashState && current_screen_type != SCREEN_REST;
    for (int i = 0; i < LibraryPanel::BOOK_COUNT; ++i) {
        const bool open = booksScreen && pGUIWindow_CurrentMenu->eWindowType == libraryBookEntries[i].windowType;
        bookViews[i].selected = open || (libraryHover.kind == LibraryHitKind::LIBRARY_HIT_BOOK && libraryHover.index == i);
        const bool notice = (i == 0 && bFlashQuestBook) || (i == 1 && bFlashAutonotesBook) || (i == 4 && bFlashHistoryBook);
        bookViews[i].notice = notice && flashOn;
    }

    std::array<LibraryActionView, LibraryPanel::ACTION_COUNT> actionViews = {};
    for (int i = 0; i < LibraryPanel::ACTION_COUNT; ++i)
        actionViews[i].highlighted = libraryHover.kind == LibraryHitKind::LIBRARY_HIT_ACTION && libraryHover.index == i;

    render->BeginPanelLayer();
    HudPanelDrawTarget target;
    if (!followersArea.art.isEmpty())
        gameFollowersPanel().draw(layout, followerViews, up, down, target);
    if (!libraryArea.art.isEmpty())
        gameLibraryPanel().draw(layout, bookViews, actionViews, target);
    render->EndPanelLayer();

    if (!libraryArea.art.isEmpty()) {
        drawLibraryValue(layout.libraryFoodValue(), toCompactString(pParty->GetFood()));
        drawLibraryValue(layout.libraryGoldValue(), toCompactString(pParty->GetGold()));
    }
}

void GameUI_DrawMinimapPanel() {
    if (!GameUI_HudPanelsActive() || pMovie_Track || uGameState == GAME_STATE_CHANGE_LOCATION)
        return;

    HudLayout layout = currentHudLayout();
    const HudPieceRects viewport = layout.minimapViewport();
    if (viewport.art.isEmpty())
        return;

    RgbaImage minimapImage = GameUI_RenderMinimapImage(viewport.art.size(), viewparams->uMinimapZoom);

    MinimapPanelView view;
    view.minimap = &minimapImage;

    if (game_ui_minimap_compass) {
        const RgbaImage &compass = game_ui_minimap_compass->rgba();
        const int windowWidth = 26;
        const int srcWidth = std::min(windowWidth, compass.width());
        if (srcWidth > 0 && compass.height() > 0) {
            // The classic compass window is 26 logical pixels wide and slides with the view yaw.
            int srcX = 256 - static_cast<int>(std::floor(static_cast<float>(pParty->_viewYaw) * 0.1171875f + 0.5f));
            srcX = std::clamp(srcX, 0, std::max(0, compass.width() - srcWidth));
            view.compass = &compass;
            view.compassSrc = Recti(srcX, 0, srcWidth, compass.height());
        }
    }

    if (game_ui_btn_zoomin && game_ui_btn_zoomin->width() > 0 && game_ui_btn_zoomin->height() > 0)
        view.zoomIn = &game_ui_btn_zoomin->rgba();
    if (game_ui_btn_zoomout && game_ui_btn_zoomout->width() > 0 && game_ui_btn_zoomout->height() > 0)
        view.zoomOut = &game_ui_btn_zoomout->rgba();

    const Pointi mouseLogical = mouse->position();
    view.zoomInHighlighted = layout.minimapZoomIn().logical.contains(mouseLogical);
    view.zoomOutHighlighted = layout.minimapZoomOut().logical.contains(mouseLogical);

    render->BeginPanelLayer();
    HudPanelDrawTarget target;
    gameMinimapPanel().draw(layout, view, target);
    render->EndPanelLayer();
}

static bool staminaBarVisible() {
    if (!pParty || partyStamina.maximum() <= 0.0f)
        return false;
    return partyStamina.fraction() < 0.999f;
}

static Color staminaBarColor(float fraction, bool exhausted) {
    if (exhausted || fraction <= 0.0f)
        return hudPalette.Red;
    if (fraction < 0.35f)
        return hudPalette.Yellow;
    return hudPalette.Sprout;
}

static void drawStaminaBarFullscreen() {
    if (pMovie_Track || !staminaBarVisible())
        return;

    HudLayout layout = currentHudLayout();
    if (layout.scale() <= 0.0f || layout.input().windowSize.w <= 0 || layout.input().windowSize.h <= 0)
        return;

    const Sizei windowSize = layout.input().windowSize;
    const float scale = layout.scale();
    const int barWidth = std::max(120, static_cast<int>(std::lround(300.0f * scale)));
    const int barHeight = std::max(4, static_cast<int>(std::lround(8.0f * scale)));
    const int border = std::max(1, static_cast<int>(std::lround(2.0f * scale)));
    const int margin = std::max(4, static_cast<int>(std::lround(4.0f * scale)));
    const int x = (windowSize.w - barWidth) / 2;
    const int y = std::max(border, windowSize.h - margin - border - barHeight);
    const float fraction = partyStamina.fraction();

    render->BeginPanelLayer();
    HudPanelDrawTarget target;
    target.fillRect(Recti(x - border, y - border, barWidth + 2 * border, barHeight + 2 * border), hudPalette.Glass);
    target.fillRect(Recti(x - border, y - border, barWidth + 2 * border, border), hudPalette.Sage);
    target.fillRect(Recti(x - border, y + barHeight, barWidth + 2 * border, border), hudPalette.Sage);
    target.fillRect(Recti(x - border, y, border, barHeight), hudPalette.Sage);
    target.fillRect(Recti(x + barWidth, y, border, barHeight), hudPalette.Sage);
    const int fillWidth = static_cast<int>(std::lround(barWidth * std::clamp(fraction, 0.0f, 1.0f)));
    if (fillWidth > 0)
        target.fillRect(Recti(x, y, fillWidth, barHeight), staminaBarColor(fraction, partyStamina.isExhausted()));
    render->EndPanelLayer();
}

static void drawStaminaBarWindowed() {
    if (!render || pMovie_Track || !staminaBarVisible())
        return;

    const Recti bar(220, 330, 200, 6);
    const float fraction = partyStamina.fraction();
    render->FillRect(Recti(bar.x - 2, bar.y - 2, bar.w + 4, bar.h + 4), hudPalette.Glass);
    render->FillRect(Recti(bar.x - 2, bar.y - 2, bar.w + 4, 2), hudPalette.Sage);
    render->FillRect(Recti(bar.x - 2, bar.y + bar.h, bar.w + 4, 2), hudPalette.Sage);
    render->FillRect(Recti(bar.x - 2, bar.y, 2, bar.h), hudPalette.Sage);
    render->FillRect(Recti(bar.x + bar.w, bar.y, 2, bar.h), hudPalette.Sage);
    const int fillWidth = static_cast<int>(std::lround(bar.w * std::clamp(fraction, 0.0f, 1.0f)));
    if (fillWidth > 0)
        render->FillRect(Recti(bar.x, bar.y, fillWidth, bar.h), staminaBarColor(fraction, partyStamina.isExhausted()));
}

void GameUI_DrawPartyEffects() {
    if (!isFullscreenGameplay())
        return;
    drawStaminaBarFullscreen();

    std::vector<EffectsStripItem> items;
    items.reserve(18);
    for (int i = 0; i < static_cast<int>(spellBuffsAtRightPanel.size()); ++i) {
        if (!pParty->pPartyBuffs[spellBuffsAtRightPanel[i]].Active())
            continue;
        const std::shared_ptr<GraphicsImage> &icon = party_buff_icons[i];
        if (!icon || icon->width() < 16 || icon->height() < 8)
            continue;
        const AtlasLayout atlas({16, 8}, {icon->width() / 16, icon->height() / 8});
        const int frame = (animTimer->time().realtimeMilliseconds() / 20 + 20 * pPartySpellbuffsUI_smthns[i]) % 126;
        items.push_back({&icon->rgba(), atlas[frame], Color(255, 255, 255)});
    }

    const Duration frameTime = animTimer->time() * 50 / 128;
    auto pushIcon = [&items](const std::shared_ptr<GraphicsImage> &icon) {
        if (icon && icon->width() > 0 && icon->height() > 0)
            items.push_back({&icon->rgba(), Recti(0, 0, icon->width(), icon->height()), Color(255, 255, 255)});
    };

    if (pParty->FlyActive())
        pushIcon(pIconsFrameTable->animationFrame(uIconIdx_FlySpell, pParty->bFlying ? frameTime : 0_ticks));
    if (pParty->WaterWalkActive())
        pushIcon(pIconsFrameTable->animationFrame(uIconIdx_WaterWalk,
                                                  (pParty->uFlags & PARTY_FLAG_STANDING_ON_WATER) ? frameTime : 0_ticks));
    if (pParty->TorchlightActive())
        pushIcon(pIconsFrameTable->animationFrame(game_ui_torchLight, animTimer->time()));
    if (pParty->wizardEyeActive())
        pushIcon(pIconsFrameTable->animationFrame(game_ui_wizardEye, animTimer->time()));

    if (items.empty())
        return;

    HudLayout layout = currentHudLayout();
    render->BeginPanelLayer();
    HudPanelDrawTarget target;
    EffectsStripPanel panel;
    panel.draw(layout, items, target);
    render->EndPanelLayer();
}

void GameUI_DrawStatusTextLine() {
    if (!render->isFullscreenHud() || !engine || !engine->_statusBar)
        return;
    if (engine->_statusBar->get().empty())
        return;

    // The strip keeps the place above the status panel even while the panel itself is hidden by its toggle.
    HudLayout layout = currentHudLayout(true);
    const HudPieceRects strip = layout.statusTextLine();
    if (strip.art.isEmpty() || strip.logical.isEmpty())
        return;

    render->BeginPanelLayer();
    HudPanelDrawTarget target;
    target.fillRect(strip.art, hudPalette.Glass);
    const int border = std::max(1, static_cast<int>(std::lround(2.0 * layout.scale())));
    target.fillRect(Recti(strip.art.x, strip.art.y, strip.art.w, border), hudPalette.Sage);
    target.fillRect(Recti(strip.art.x, strip.art.y + strip.art.h - border, strip.art.w, border), hudPalette.Sage);
    target.fillRect(Recti(strip.art.x, strip.art.y, border, strip.art.h), hudPalette.Sage);
    target.fillRect(Recti(strip.art.x + strip.art.w - border, strip.art.y, border, strip.art.h), hudPalette.Sage);
    render->EndPanelLayer();

    engine->_statusBar->drawTextCentered(strip.logical);
}

bool GameUI_HandleHudPanelClick(Pointi logical) {
    if (!GameUI_HudPanelsActive() || pGUIWindow_CastTargetedSpell)
        return false;
    if (isOverInternalScreenControl(logical))
        return false;

    HudLayout layout = currentHudLayout();
    const FollowerHit followerHit = FollowersPanel::hitTest(layout, logical);
    if (followerHit.kind != FollowerHitKind::FOLLOWER_HIT_NONE) {
        if (followerHit.kind == FollowerHitKind::FOLLOWER_HIT_PORTRAIT) {
            engine->_messageQueue->clear();
            engine->_messageQueue->addMessageCurrentFrame(
                followerHit.slot == 0 ? UIMSG_StartHireling1Dialogue : UIMSG_StartHireling2Dialogue, 0, 0);
        } else if (followerHit.kind == FollowerHitKind::FOLLOWER_HIT_ARROW_UP) {
            scrollHirelings(-1);
        } else if (followerHit.kind == FollowerHitKind::FOLLOWER_HIT_ARROW_DOWN) {
            scrollHirelings(1);
        }
        return true;
    }

    const MinimapHit minimapHit = MinimapPanel::hitTest(layout, logical);
    if (minimapHit.kind != MinimapHitKind::MINIMAP_HIT_NONE) {
        if (minimapHit.kind == MinimapHitKind::MINIMAP_HIT_ZOOM_IN) {
            engine->_messageQueue->clear();
            engine->_messageQueue->addMessageCurrentFrame(UIMSG_ClickZoomInBtn, 0, 0);
        } else if (minimapHit.kind == MinimapHitKind::MINIMAP_HIT_ZOOM_OUT) {
            engine->_messageQueue->clear();
            engine->_messageQueue->addMessageCurrentFrame(UIMSG_ClickZoomOutBtn, 0, 0);
        } else if (minimapHit.kind == MinimapHitKind::MINIMAP_HIT_VIEWPORT) {
            GameUI_handleHintMessage(UIMSG_ShowStatus_DateTime, 0);
        }
        return true;
    }

    const LibraryHit libraryHit = LibraryPanel::hitTest(layout, logical);
    if (libraryHit.kind == LibraryHitKind::LIBRARY_HIT_NONE)
        return false;

    if (libraryHit.kind == LibraryHitKind::LIBRARY_HIT_BOOK) {
        engine->_messageQueue->clear();
        engine->_messageQueue->addMessageCurrentFrame(libraryBookEntries[libraryHit.index].message, 0, 0);
    } else if (libraryHit.kind == LibraryHitKind::LIBRARY_HIT_ACTION) {
        engine->_messageQueue->clear();
        engine->_messageQueue->addMessageCurrentFrame(libraryActionEntries[libraryHit.index].message, 0, 0);
    } else if (libraryHit.kind == LibraryHitKind::LIBRARY_HIT_FOOD) {
        GameUI_handleHintMessage(UIMSG_ShowStatus_Food, 0);
    } else if (libraryHit.kind == LibraryHitKind::LIBRARY_HIT_GOLD) {
        GameUI_handleHintMessage(UIMSG_ShowStatus_Funds, 0);
    }
    return true;
}

bool GameUI_WriteHudPanelHint(Pointi logical) {
    if (!GameUI_HudPanelsActive())
        return false;
    if (isOverInternalScreenControl(logical))
        return false;

    HudLayout layout = currentHudLayout();
    const FollowerHit followerHit = FollowersPanel::hitTest(layout, logical);
    if (followerHit.kind != FollowerHitKind::FOLLOWER_HIT_NONE) {
        if (followerHit.kind == FollowerHitKind::FOLLOWER_HIT_PORTRAIT) {
            FlatHirelings hirelings;
            hirelings.Prepare();
            const int index = pParty->hirelingScrollPosition + followerHit.slot;
            if (index < static_cast<int>(hirelings.Size()))
                engine->_statusBar->setPermanent(NameAndTitle(hirelings.Get(index)));
            else
                engine->_statusBar->clearPermanent();
        } else {
            engine->_statusBar->clearPermanent();
        }
        return true;
    }

    const MinimapHit minimapHit = MinimapPanel::hitTest(layout, logical);
    if (minimapHit.kind != MinimapHitKind::MINIMAP_HIT_NONE) {
        switch (minimapHit.kind) {
        case MinimapHitKind::MINIMAP_HIT_ZOOM_IN:
            engine->_statusBar->setPermanent(LSTR_ZOOM_IN);
            break;
        case MinimapHitKind::MINIMAP_HIT_ZOOM_OUT:
            engine->_statusBar->setPermanent(LSTR_ZOOM_OUT);
            break;
        case MinimapHitKind::MINIMAP_HIT_VIEWPORT:
            engine->_statusBar->setPermanent(GameUI_GetMinimapHintText(layout.minimapViewport().logical));
            break;
        default:
            engine->_statusBar->clearPermanent();
            break;
        }
        return true;
    }

    const LibraryHit libraryHit = LibraryPanel::hitTest(layout, logical);
    if (libraryHit.kind == LibraryHitKind::LIBRARY_HIT_NONE)
        return false;

    switch (libraryHit.kind) {
    case LibraryHitKind::LIBRARY_HIT_BOOK:
        engine->_statusBar->setPermanent(localization->str(libraryBookEntries[libraryHit.index].label));
        break;
    case LibraryHitKind::LIBRARY_HIT_ACTION:
        engine->_statusBar->setPermanent(localization->str(libraryActionEntries[libraryHit.index].label));
        break;
    case LibraryHitKind::LIBRARY_HIT_FOOD:
        GameUI_handleHintMessage(UIMSG_ShowStatus_Food, 0);
        break;
    case LibraryHitKind::LIBRARY_HIT_GOLD:
        GameUI_handleHintMessage(UIMSG_ShowStatus_Funds, 0);
        break;
    default:
        engine->_statusBar->clearPermanent();
        break;
    }
    return true;
}

//----- (0041B0C9) --------------------------------------------------------
void GameUI_DrawLifeManaBars() {
    if (isFullscreenGameplay())
        return;
    if (current_screen_type == SCREEN_GAME)
        drawStaminaBarWindowed();

    bool party5 = pParty->pCharacters.size() > 4;
    for (int i = 0; i < pParty->pCharacters.size(); ++i) {
        if (pParty->pCharacters[i].health > 0) {
            int v17 = 0;
            if (!party5 && (i == 2 || i == 3)) v17 = 2;
            int barX = v17 + (party5 ? pHealthBarPos5[i] : pHealthBarPos[i]);
            double hpFillRatio = (double)pParty->pCharacters[i].health / (double)pParty->pCharacters[i].GetMaxHealth();

            std::shared_ptr<GraphicsImage> pTextureHealth = game_ui_bar_green;
            if (hpFillRatio > 0.5) {
                if (hpFillRatio > 1.0)
                    hpFillRatio = 1.0;
            } else if (hpFillRatio > 0.25) {
                pTextureHealth = game_ui_bar_yellow;
            } else if (hpFillRatio > 0.0) {
                pTextureHealth = game_ui_bar_red;
            }
            if (hpFillRatio > 0.0) {
                int height = pTextureHealth->height() * hpFillRatio;
                render->SetUIClipRect(Recti(
                    barX,
                    pTextureHealth->height() - height + pHealthManaBarYPos,
                    pTextureHealth->width(),
                    height));
                render->DrawQuad2D(pTextureHealth, {barX, pHealthManaBarYPos});
                render->ResetUIClipRect();
            }
        }
        if (pParty->pCharacters[i].mana > 0) {
            double mpFillRatio = (double)pParty->pCharacters[i].mana / (double)pParty->pCharacters[i].GetMaxMana();
            if (mpFillRatio > 1.0)
                mpFillRatio = 1.0;
            int v17 = 0;
            if (!party5 && i == 2) v17 = 1;
            int barX = v17 + (party5 ? pManaBarPos5[i] : pManaBarPos[i]);
            int height = mpFillRatio * game_ui_bar_blue->height();
            render->SetUIClipRect(Recti(
                barX,
                game_ui_bar_blue->height() - height + pHealthManaBarYPos,
                game_ui_bar_blue->width(), height));
            render->DrawQuad2D(game_ui_bar_blue, {barX, pHealthManaBarYPos});
            render->ResetUIClipRect();
        }
    }
}

//----- (0041B3B6) --------------------------------------------------------
void GameUI_DrawRightPanel() {
    render->DrawQuad2D(game_ui_right_panel_frame, {pClassicPageRect.x + pClassicPageRect.w - 1, 0});
}

//----- (0041B3E2) --------------------------------------------------------
void GameUI_DrawRightPanelFrames() {
    render->DrawQuad2D(game_ui_topframe, {0, 0});
    render->DrawQuad2D(game_ui_leftframe, {0, 8});
    render->DrawQuad2D(game_ui_rightframe, {468, 0});
    render->DrawQuad2D(game_ui_bottomframe, {0, 352});
    GameUI_DrawRightPanelItems();

    // render->EndScene();
    // render->Present();
}

void GameUI_WritePointedObjectStatusString() {
    int requiredSkillpoints;
    UIMessageType pMessageType1;
    int invmatrixindex;
    Vis_PIDAndDepth pickedObject;
    signed int pickedObjectID = 0;
    BLVFace *pFace;
    UIMessageType pMessageType2;
    UIMessageType pMessageType3;
    int pX;
    int pY;

    // int testing;

    Pointi mousePos = mouse->position();
    pX = mousePos.x;
    pY = mousePos.y;
    Sizei renDims = render->GetRenderDimensions();
    Recti logical = render->logicalRect();
    if (!logical.contains(Pointi(pX, pY)))
        return;

    if (render->isFullscreenHud() && GameUI_WriteHudPanelHint(mousePos)) {
        uLastPointedObjectID = Pid::dummy();
        return;
    }

    auto shouldMirror = [&](GUIWindow *pWindow) -> bool {
        if (pWindow->eWindowType != WINDOW_DIALOGUE)
            return true;
        if (current_screen_type == SCREEN_NPC_DIALOGUE)
            return true;
        if (current_screen_type == SCREEN_HOUSE && currentHouseNpc != -1 && currentHouseNpc < (int)houseNpcs.size())
            return houseNpcs[currentHouseNpc].type == HOUSE_NPC;
        return false;
    };

    if (current_screen_type == SCREEN_GAME) {
        bool fullscreenWorld = render->isFullscreenHud();
        bool inClassicWorldBounds = !fullscreenWorld && pX <= (renDims.w - 1) * 0.73125 && pY <= (renDims.h - 1) * 0.73125;
        if (fullscreenWorld || inClassicWorldBounds) {
            if (!fullscreenWorld && !pClassicPageRect.contains(Pointi(pX, pY))) {
                if (uLastPointedObjectID)
                    engine->_statusBar->clearPermanent();
                uLastPointedObjectID = Pid();
                return;
            }

            if (fullscreenWorld) {
                HudLayout layout = currentHudLayout();
                int slot = StatusPanel::slotAt(layout, Pointi(pX, pY));
                if (slot >= 0) {
                    if (StatusPanel::healthBarRect(layout, slot).contains(mousePos) ||
                        StatusPanel::manaBarRect(layout, slot).contains(mousePos)) {
                        GameUI_handleHintMessage(UIMSG_ShowStatus_ManaHP, slot + 1);
                    } else {
                        GameUI_handleHintMessage(UIMSG_ShowStatus_Player, slot);
                    }
                    uLastPointedObjectID = Pid::dummy();
                    return;
                }
            }

            Vis_PIDAndDepth pickedObject = engine->PickMouseForInfo();
            pickedObjectID = (signed)pickedObject.pid.id();
            if (pickedObject.pid.type() == OBJECT_Sprite) {
                if (pObjectTable->pObjects[pSpriteObjects[pickedObjectID].uObjectDescID].uFlags & OBJECT_DESC_UNPICKABLE) {
                    engine->_statusBar->clearPermanent();
                    uLastPointedObjectID = Pid();
                    return;
                }
                if (pickedObject.depth >= engine->config->gameplay.MouseInteractionDepth.value() || pParty->pPickedItem.itemId != ITEM_NULL) {
                    engine->_statusBar->setPermanent(pSpriteObjects[pickedObjectID].containing_item.GetDisplayName());
                } else {
                    engine->_statusBar->setPermanent(LSTR_GET_S, pSpriteObjects[pickedObjectID].containing_item.GetDisplayName());
                } // intentional fallthrough
            } else if (pickedObject.pid.type() == OBJECT_Decoration) {
                if (!pLevelDecorations[pickedObjectID].uEventID) {
                    std::string pText;
                    if (pLevelDecorations[pickedObjectID].IsInteractive()) {
                        pText = pNPCTopics[engine->_persistentVariables.decorVars[pLevelDecorations[pickedObjectID].eventVarId] + 380].pTopic; // 380 is the MM7 dispatch base, see EVENT_ChangeEvent.
                    } else {
                        pText = pDecorationTable->decoration(pLevelDecorations[pickedObjectID].uDecorationDescID)->hint;
                    }
                    engine->_statusBar->setPermanent(pText);
                } else {
                    std::string hintString = getEventHintString(pLevelDecorations[pickedObjectID].uEventID);
                    if (!hintString.empty())
                        engine->_statusBar->setPermanent(hintString);
                } // intentional fallthrough
            } else if (pickedObject.pid.type() == OBJECT_Face) {
                if (pickedObject.depth < engine->config->gameplay.MouseInteractionDepth.value()) {
                    std::string newString;
                    if (uCurrentlyLoadedLevelType != LEVEL_INDOOR) {
                        const BLVFace &face = pOutdoor->faces[pickedObject.pid.id()];
                        short triggeredId = face.eventId;
                        if (triggeredId != 0)
                            newString = getEventHintString(face.eventId);
                    } else {
                        pFace = &pIndoor->faces[pickedObjectID];
                        if (pFace->attributes & FACE_INDICATE) {
                            unsigned short eventId = pFace->eventId;
                            if (eventId != 0)
                                newString = getEventHintString(eventId);
                        }
                    }
                    if (!newString.empty()) {
                        engine->_statusBar->setPermanent(newString);
                        uLastPointedObjectID = pickedObject.pid;
                        return;
                    }
                }
                engine->_statusBar->clearPermanent();
                uLastPointedObjectID = Pid();
                return;
            } else if (pickedObject.pid.type() == OBJECT_Actor) {
                engine->_statusBar->setPermanent(pActors[pickedObjectID].GetDisplayName());
            }
            if (!pickedObject.pid && uLastPointedObjectID)
                engine->_statusBar->clearPermanent();
            uLastPointedObjectID = pickedObject.pid;
            return;
        }
    } else if (current_screen_type == SCREEN_CHEST) {
        if (pX <= (renDims.w - 1) * 0.73125 &&
            pY <= (renDims.h - 1) * 0.73125) { // if in chest area
            if (Chest::ChestUI_WritePointedObjectStatusString()) {
                return;
            } else if (uLastPointedObjectID) { // not found so reset
                engine->_statusBar->clearPermanent();
            }
            uLastPointedObjectID = Pid();
            return;
        }
    } else {
        // if (pX <= (window->GetWidth() - 1) * 0.73125 && pY <=
        // (window->GetHeight() - 1) * 0.73125) {
        if (current_screen_type == SCREEN_CHARACTERS) {
            if (current_character_screen_window ==
                WINDOW_CHARACTER_INVENTORY) {
                if (pParty->hasActiveCharacter() && pY > 0 && pY < 350 && pX >= 13 &&
                    pX <= 462) { // inventory poitned
                    // inventoryYCoord = (pY - 17) / 32;
                    // inventoryXCoord = (pX - 14) / 32;
                    // invMatrixIndex = inventoryXCoord + (INVETORYSLOTSWIDTH *
                    // inventoryYCoord);
                    Pointi gridPos = mapToInventoryGrid(Pointi(pX, pY), Pointi(14, 17));

                    // if (mouse.x <= 13 || mouse.x >= 462)
                    // return;
                    // testing =
                    // pParty->activeCharacter().GetItemIDAtInventoryIndex(invmatrixindex);
                    InventoryEntry pItemGen =
                        pParty->activeCharacter().inventory.entry(gridPos);

                    // TODO(captainurist): get rid of this std::to_underlying cast.
                    if (pItemGen) pickedObjectID = std::to_underlying(pItemGen->itemId);
                    // if (!pItemID)
                    // return;
                    // item =
                    // &pParty->activeCharacter().pInventoryItemList[pItemID -
                    // 1];

                    // v14 = render->pActiveZBuffer[pX +
                    // pSRZBufferLineOffsets[pY]];
                    if (pickedObjectID == 0 || pickedObjectID == -65536 ||
                        pickedObjectID >= 5000) {
                        if (uLastPointedObjectID)
                            engine->_statusBar->clearPermanent();
                        uLastPointedObjectID = Pid();
                        // return;
                    } else {
                        engine->_statusBar->setPermanent(pItemGen->GetDisplayName());
                        uLastPointedObjectID = Pid::dummy();
                        return;
                    }
                }
            }
        }

        // else if inventory

        for (GUIWindow *pWindow : lWindowList) {
            if (render->isFullscreenHud() && pWindow == pPrimaryWindow.get())
                break;

            if (pWindow->Contains(pX, pY)) {
                for (GUIButton *pButton : pWindow->vButtons) {
                    switch (pButton->uButtonType) {
                        case BUTTON_TYPE_NORMAL: // for dialogue window
                            if (pButton->Contains(pX, pY)) {
                                if (shouldMirror(pWindow))
                                    engine->_statusBar->setPermanent(pButton->label);
                                pMessageType1 = (UIMessageType)pButton->uData;
                                if (pMessageType1)
                                    GameUI_handleHintMessage(pMessageType1, pButton->msg_param);

                                uLastPointedObjectID = Pid::dummy();
                                return;
                            }
                            break;
                        case BUTTON_TYPE_CHARACTER: // hovering over portraits
                            if (pButton->containsOval(mousePos)) {
                                engine->_statusBar->setPermanent(pButton->label); // for character name
                                pMessageType2 = (UIMessageType)pButton->uData;
                                if (pMessageType2 != 0)
                                    GameUI_handleHintMessage(pMessageType2, pButton->msg_param);

                                uLastPointedObjectID = Pid::dummy();
                                return;
                            }
                            break;
                        case BUTTON_TYPE_SKILLS: // hovering over buttons
                            if (pButton->Contains(pX, pY)) {
                                Skill skill = static_cast<Skill>(pButton->msg_param);
                                int skillLevel = pParty->activeCharacter().getSkillValue(skill).level();
                                requiredSkillpoints = skillLevel + 1;

                                if (skills_max_level[skill] <= skillLevel) {
                                    engine->_statusBar->setPermanent(LSTR_YOU_HAVE_ALREADY_MASTERED_THIS_SKILL);
                                } else if (pParty->activeCharacter().uSkillPoints < requiredSkillpoints) {
                                    engine->_statusBar->setPermanent(LSTR_YOU_NEED_D_MORE_SKILL_POINTS_TO_ADVANCE, requiredSkillpoints - pParty->activeCharacter().uSkillPoints);
                                } else {
                                    engine->_statusBar->setPermanent(LSTR_CLICKING_HERE_WILL_SPEND_D_SKILL_POINTS, requiredSkillpoints);
                                }

                                uLastPointedObjectID = Pid::dummy();
                                return;
                            }
                            break;
                    }
                }
            }

            // ?? if we get here nothing is curos over??
            if (uLastPointedObjectID) // not found so reset
                engine->_statusBar->clearPermanent();
            uLastPointedObjectID = Pid();

            if (pWindow->frameRect.h == 480)
                return; // A full-screen window covers the ones behind it.
        }
        // The game never gets to this point even in the original. It's also
        // bugged(neither branch displays anything).
        // TODO(_) fix these and move them up before the window check loop.

        // gets here when glitched

        /* if (current_screen_type == SCREEN_HOUSE) // this is required
        when displaying inventory in a house/shop??
        {
        if (window_SpeakInHouse->currentDialogue() != DIALOGUE_SHOP_BUY_STANDARD
        || (v16 = render->pActiveZBuffer[pX + pSRZBufferLineOffsets[pY]], v16 ==
        0)
        || v16 == -65536)
        {
        if (uLastPointedObjectID != 0)
        {
        engine->_statusBar->clearPermanent();
        }
        uLastPointedObjectID = 0;
        return;
        }
        pItemGen = (ItemGen *)((char *)&pParty->pPickedItem + 36 * (v16 + 12 *
        (unsigned int)window_SpeakInHouse->ptr_1C) + 4);
        engine->_statusBar->setPermanent(pItemGen->GetDisplayName());
        engine->_statusBar->clearPermanent();
        uLastPointedObjectID = 0;
        return;
        }
        */

        //}
    }

    // no windows active -outside of game screen area only
    if (!render->isFullscreenHud() && !lWindowList.empty()) {
        GUIWindow *win = lWindowList.back();
        if (win->Contains(pX, pY)) {
            // TODO(pskelton): this looks duplicated extract
            for (GUIButton *pButton : win->vButtons) {
                switch (pButton->uButtonType) {
                    case BUTTON_TYPE_NORMAL:
                        if (pButton->Contains(mousePos)) {
                            pMessageType3 = (UIMessageType)pButton->uData;
                            if (pMessageType3 == 0) { // For books
                                engine->_statusBar->setPermanent(pButton->label);
                            } else {
                                GameUI_handleHintMessage(pMessageType3, pButton->msg_param);
                            }
                            uLastPointedObjectID = Pid::dummy();
                            return;
                        }
                        break;
                    case BUTTON_TYPE_CHARACTER: // hovering over portraits
                        if (pButton->containsOval(mousePos)) {
                            engine->_statusBar->setPermanent(pButton->label); // for character name
                            pMessageType2 = (UIMessageType)pButton->uData;
                            if (pMessageType2 != 0)
                                GameUI_handleHintMessage(pMessageType2, pButton->msg_param);
                            uLastPointedObjectID = Pid::dummy();
                            return;
                        }
                        break;
                    case BUTTON_TYPE_SKILLS:
                        // is this one needed?
                        assert(false); // how does this work?
                             /*                if (pX >= pButton->uX && pX <=
                             pButton->uZ
                             && pY >= pButton->uY && pY <= pButton->uW)
                             {
                             requiredSkillpoints =
                             (pParty->activeCharacter().pActiveSkills[pButton->msg_param]
                             & 0x3F) + 1;

                             std::string str;
                             if (pParty->activeCharacter().uSkillPoints <
                             requiredSkillpoints)      str =
                             localization->formatString(
                             LSTR_YOU_NEED_D_MORE_SKILL_POINTS_TO_ADVANCE, requiredSkillpoints -
                             pParty->activeCharacter().uSkillPoints);
                             else      str =
                             localization->formatString(
                             LSTR_CLICKING_HERE_WILL_SPEND_D_SKILL_POINTS, requiredSkillpoints);
                             engine->_statusBar->setPermanent(str);
                             uLastPointedObjectID = 1;
                             return;
                             }*/
                        break;
                }
            }
        }
    }

    if (uLastPointedObjectID)
        engine->_statusBar->clearPermanent();
    uLastPointedObjectID = Pid();
}

//----- (0044158F) --------------------------------------------------------
void GameUI_DrawCharacterSelectionFrame() {
    if (isFullscreenGameplay())
        return;

    if (pParty->hasActiveCharacter())
        render->DrawQuad2D(game_ui_player_selection_frame,
            {playerPortraitX(pParty->activeCharacterIndex()) - 9, 380});
}

//----- (0044162D) --------------------------------------------------------
void GameUI_DrawPartySpells() {
    if (isFullscreenGameplay())
        return;

    for (int i = 0; i < spellBuffsAtRightPanel.size(); ++i) {
        if (pParty->pPartyBuffs[spellBuffsAtRightPanel[i]].Active()) {
            std::shared_ptr<GraphicsImage> icon = party_buff_icons[i];
            AtlasLayout layout({16, 8}, {icon->width() / 16, icon->height() / 8});
            int frame = (animTimer->time().realtimeMilliseconds() / 20 + 20 * pPartySpellbuffsUI_smthns[i]) % 126;
            render->DrawQuad2D(icon, layout[frame], pPartySpellbuffsUI_XYs[i]);
        }
    }

    if (current_screen_type == SCREEN_GAME || current_screen_type == SCREEN_NPC_DIALOGUE) {
        // Flight / water walk animation is purposefully slowed down compared to what's in the data files.
        Duration frameTime = animTimer->time() * 50 / 128;

        std::shared_ptr<GraphicsImage> spell_texture;

        if (pParty->FlyActive()) {
            if (pParty->bFlying) {
                spell_texture = pIconsFrameTable->animationFrame(uIconIdx_FlySpell, frameTime);
            } else {
                spell_texture = pIconsFrameTable->animationFrame(uIconIdx_FlySpell, 0_ticks);
            }
            render->DrawQuad2D(spell_texture, {8, 8});
        }

        if (pParty->WaterWalkActive()) {
            if (pParty->uFlags & PARTY_FLAG_STANDING_ON_WATER) {
                spell_texture = pIconsFrameTable->animationFrame(uIconIdx_WaterWalk, frameTime);
            } else {
                spell_texture = pIconsFrameTable->animationFrame(uIconIdx_WaterWalk, 0_ticks);
            }
            render->DrawQuad2D(spell_texture, {396, 8});
        }
    }

    for (int i = 0; i < pParty->pCharacters.size(); ++i) {
        int buffX = playerPortraitX(i) + (pParty->pCharacters.size() > 4 ? 63 : 72);
        if (pParty->pCharacters[i].pCharacterBuffs[CHARACTER_BUFF_HAMMERHANDS].Active())
            render->DrawQuad2D(game_ui_playerbuff_hammerhands, {buffX, 427});
        if (pParty->pCharacters[i].pCharacterBuffs[CHARACTER_BUFF_BLESS].Active())
            render->DrawQuad2D(game_ui_playerbuff_bless, {buffX, 393});
        if (pParty->pCharacters[i].pCharacterBuffs[CHARACTER_BUFF_PRESERVATION].Active())
            render->DrawQuad2D(game_ui_playerbuff_preservation, {buffX, 410});
        if (pParty->pCharacters[i].pCharacterBuffs[CHARACTER_BUFF_PAIN_REFLECTION].Active())
            render->DrawQuad2D(game_ui_playerbuff_pain_reflection, {buffX, 444});
    }
}

//----- (004921C1) --------------------------------------------------------
void GameUI_DrawPortraits() {
    if (isFullscreenGameplay())
        return;

    std::shared_ptr<GraphicsImage> pPortrait;

    for (int i = 0; i < pParty->pCharacters.size(); ++i) {
        Character *pPlayer = &pParty->pCharacters[i];
        if (pPlayer->IsEradicated()) {
            pPortrait = game_ui_player_face_eradicated[i];
            if (pParty->pPartyBuffs[PARTY_BUFF_INVISIBILITY].Active()) {
                render->DrawQuad2D(pPortrait, {playerPortraitX(i), 387}, colorTable.MediumGrey); // was 388
            } else {
                render->DrawQuad2D(pPortrait, {playerPortraitX(i) + 1, 387}); // was 388
            }
            continue;
        }
        if (pPlayer->IsDead()) {
            pPortrait = game_ui_player_face_dead[i];
            if (pParty->pPartyBuffs[PARTY_BUFF_INVISIBILITY].Active()) {
                render->DrawQuad2D(pPortrait, {playerPortraitX(i), 388}, colorTable.MediumGrey);
            } else {
                render->DrawQuad2D(pPortrait, {playerPortraitX(i) + 1, 388});
            }
            continue;
        }

        int faceTextureIndex = 1;
        if (pPlayer->portrait == PORTRAIT_TALK) {
            faceTextureIndex = pPlayer->talkAnimation.currentFrameIndex();
        } else {
            faceTextureIndex = pPortraitFrameTable->animationFrameIndex(pPortraitFrameTable->animationId(pPlayer->portrait),
                                                                        pPlayer->portraitTimePassed);
        }
        if (true /* || pPlayer->uExpressionImageIndex != pFrame->uTextureID - 1*/) {
            pPlayer->portraitImageIndex = faceTextureIndex - 1;
            pPortrait = game_ui_player_faces[i][pPlayer->portraitImageIndex]; // pFace = (Texture_MM7*)game_ui_player_faces[i][pFrame->uTextureID];
            if (pParty->pPartyBuffs[PARTY_BUFF_INVISIBILITY].Active()) {
                render->DrawQuad2D(pPortrait, {playerPortraitX(i), 388}, colorTable.MediumGrey);
            } else {
                render->DrawQuad2D(pPortrait, {playerPortraitX(i) + 1, 388});
            }
            continue;
        }
    }
    if (pParty->bTurnBasedModeOn) {
        if (pTurnEngine->turn_stage != TE_WAIT) {
            if (pTurnEngine->pQueue[0].uPackedID.type() == OBJECT_Character) {
                for (unsigned i = 0; i < pTurnEngine->pQueue.size(); ++i) {
                    if (pTurnEngine->pQueue[i].uPackedID.type() != OBJECT_Character)
                        break;

                    std::shared_ptr<GraphicsImage> alert_texture = game_ui_player_alert_green;
                    if (pParty->GetRedAlert()) {
                        alert_texture = game_ui_player_alert_red;
                    } else if (pParty->GetYellowAlert()) {
                        alert_texture = game_ui_player_alert_yellow;
                    }

                    render->DrawQuad2D(alert_texture,
                        {playerPortraitX(pTurnEngine->pQueue[i].uPackedID.id()) - 4, 384}); // was 385
                }
            }
        }
    } else {
        for (int i = 0; i < pParty->pCharacters.size(); ++i) {
            if (pParty->pCharacters[i].CanAct() && !pParty->pCharacters[i].timeToRecovery) {
                std::shared_ptr<GraphicsImage> alert_texture = game_ui_player_alert_green;
                if (pParty->GetRedAlert()) {
                    alert_texture = game_ui_player_alert_red;
                } else if (pParty->GetYellowAlert()) {
                    alert_texture = game_ui_player_alert_yellow;
                }

                render->DrawQuad2D(alert_texture, {playerPortraitX(i) - 4, 384}); // was 385
            }
        }
    }
}

//----- (00441498) --------------------------------------------------------
void GameUI_DrawTorchlightAndWizardEye() {
    if (isFullscreenGameplay())
        return;

    if (current_screen_type == SCREEN_GAME ||
        current_screen_type == SCREEN_MENU ||
        current_screen_type == SCREEN_OPTIONS ||
        current_screen_type == SCREEN_REST ||
        current_screen_type == SCREEN_SPELL_BOOK ||
        current_screen_type == SCREEN_CHEST ||
        current_screen_type == SCREEN_SAVEGAME ||
        current_screen_type == SCREEN_LOADGAME ||
        current_screen_type == SCREEN_CHEST_INVENTORY ||
        current_screen_type == SCREEN_BOOKS ||
        current_screen_type == SCREEN_BRANCHLESS_NPC_DIALOG ||
        current_screen_type == SCREEN_QUICK_REFERENCE) {
        if (pParty->TorchlightActive())
            render->DrawQuad2D(pIconsFrameTable->animationFrame(game_ui_torchLight, animTimer->time()), {468, 0});
        if (pParty->wizardEyeActive())
            render->DrawQuad2D(pIconsFrameTable->animationFrame(game_ui_wizardEye, animTimer->time()), {606, 0});
    }
}

//----- (00491F87) --------------------------------------------------------
void GameUI_DrawHiredNPCs() {
    if (isFullscreenGameplay())
        return;

    signed int uFrameID;

    if (!isHirelingsBlockedOnMap(engine->_currentLoadedMapId)) {
        FlatHirelings buf;
        buf.Prepare();

        for (int i = pParty->hirelingScrollPosition, count = 0; i < buf.Size() && count < 2; i++, count++) {
            std::string pContainer = fmt::format("NPC{:03}", buf.Get(i)->portraitId);
            int npcX = pHiredNPCsIconsOffsetsX[count];
            int npcY = pHiredNPCsIconsOffsetsY[count];
            render->DrawQuad2D(assets->getIcon(pContainer), {npcX, npcY});

            // Dark sacrifice animation.
            if (!buf.IsFollower(i) && buf.GetSacrificeStatus(i)->inProgress) {
                render->DrawQuad2D(
                    pIconsFrameTable->animationFrame(pIconsFrameTable->animationId("spell96"), buf.GetSacrificeStatus(i)->elapsedTime),
                    {npcX, npcY});
            }
        }
    }
}

//----- (004178FE) --------------------------------------------------------
Color UI_GetHealthManaAndOtherQualitiesStringColor(int actual_value,
                                                          int base_value) {
    uint16_t R, G, B;

    if (actual_value == base_value) {
        return colorTable.White; // Default - white.
    } else if (actual_value < base_value) {
        if (4 * actual_value >= base_value) { // Yellow, at least a quarter is left.
            R = 255, G = 255, B = 100;
        } else { // Red, less than a quarter is left.
            R = 255, G = 0, B = 0;
        }
    } else { // Green
        R = 0, G = 255, B = 0;
    }

    return Color(R, G, B);
}

//----- (00417939) --------------------------------------------------------
Color GetConditionDrawColor(Condition uConditionIdx) {
    switch (uConditionIdx) {
        case CONDITION_ZOMBIE:
        case CONDITION_GOOD:
            return ui_character_condition_normal_color;

        case CONDITION_CURSED:
        case CONDITION_WEAK:
        case CONDITION_FEAR:
        case CONDITION_DRUNK:
        case CONDITION_INSANE:
        case CONDITION_POISON_WEAK:
        case CONDITION_DISEASE_WEAK:
            return ui_character_condition_light_color;

        case CONDITION_SLEEP:
        case CONDITION_POISON_MEDIUM:
        case CONDITION_DISEASE_MEDIUM:
        case CONDITION_PARALYZED:
        case CONDITION_UNCONSCIOUS:
            return ui_character_condition_moderate_color;

        case CONDITION_POISON_SEVERE:
        case CONDITION_DISEASE_SEVERE:
        case CONDITION_DEAD:
        case CONDITION_PETRIFIED:
        case CONDITION_ERADICATED:
            return ui_character_condition_severe_color;
        default:
            assert(false);
            return Color();
    }
}

//----- (00495430) --------------------------------------------------------
std::string GetReputationString(int reputation) {
    if (reputation >= 25) {
        return localization->str(LSTR_REPUTATION_HATED);
    } else if (reputation >= 6) {
        return localization->str(LSTR_REPUTATION_UNFRIENDLY);
    } else if (reputation >= -5) {
        return localization->str(LSTR_REPUTATION_NEUTRAL);
    } else if (reputation >= -24) {
        return localization->str(LSTR_REPUTATION_FRIENDLY);
    } else {
        return localization->str(LSTR_REPUTATION_LIKED);
    }
}

void GameUI_handleHintMessage(UIMessageType type, int param) {
    switch (type) {
        case UIMSG_HintSelectRemoveQuickSpellBtn: {
            if (spellbookSelectedSpell != SPELL_NONE && spellbookSelectedSpell != pParty->activeCharacter().uQuickSpell) {
                engine->_statusBar->setPermanent(LSTR_SET_S_AS_THE_READY_SPELL, pSpellStats->pInfos[spellbookSelectedSpell].name);
            } else if (pParty->activeCharacter().uQuickSpell != SPELL_NONE) {
                engine->_statusBar->setPermanent(LSTR_CLICK_HERE_TO_REMOVE_YOUR_QUICK_SPELL);
            } else {
                engine->_statusBar->setPermanent(LSTR_SELECT_A_SPELL_THEN_CLICK_HERE_TO_SET_A);
            }
            break;
        }

        case UIMSG_Spellbook_ShowHightlightedSpellInfo: {
            if (!pParty->hasActiveCharacter())
                break;
            SpellId selectedSpell = static_cast<SpellId>(param);
            if (isHoldingMouseRightButton())
                dword_507B00_spell_info_to_draw_in_popup = selectedSpell;
            if (spellbookSelectedSpell == selectedSpell) {
                engine->_statusBar->setPermanent(LSTR_CAST_S, pSpellStats->pInfos[selectedSpell].name);
            } else {
                engine->_statusBar->setPermanent(LSTR_SELECT_S, pSpellStats->pInfos[selectedSpell].name);
            }
            break;
        }

        case UIMSG_ShowStatus_DateTime: {
            CivilTime time = pParty->GetPlayingTime().toCivilTime();
            std::string status = fmt::format(
                "{}:{:02}{} {} {} {} {}",
                time.hourAmPm,
                time.minute,
                localization->amPm(time.isPm),
                localization->dayName(time.dayOfWeek - 1),
                time.day,
                localization->monthName(time.month - 1),
                time.year);
            engine->_statusBar->setPermanent(status);
            break;
        }

        case UIMSG_ShowStatus_ManaHP: {
            Character* character = &pParty->pCharacters[param - 1];
            engine->_statusBar->setPermanent(fmt::format("{} / {} {}    {} / {} {}",
                character->GetHealth(), character->GetMaxHealth(), localization->str(LSTR_HIT_POINTS),
                character->GetMana(), character->GetMaxMana(), localization->str(LSTR_SPELL_POINTS)));
            break;
        }

        case UIMSG_ShowStatus_Player: {
            Character* character = &pParty->pCharacters[param];
            engine->_statusBar->setPermanent(fmt::format("{}: {}", NameAndTitle(character->name, character->classType),
                localization->characterConditionName(character->GetMajorConditionIdx())));
            break;
        }

        case UIMSG_ShowStatus_Food: {
            engine->_statusBar->setPermanent(LSTR_YOU_HAVE_LU_FOOD, pParty->GetFood());
            break;
        }

        case UIMSG_ShowStatus_Funds: {
            engine->_statusBar->setPermanent(LSTR_YOU_HAVE_D_TOTAL_GOLD_D_IN_THE_BANK, pParty->GetGold() + pParty->uNumGoldInBank, pParty->uNumGoldInBank);
            break;
        }

        case UIMSG_HintBeaconSlot: {
            if (pGUIWindow_CurrentMenu)
                (dynamic_cast<GUIWindow_LloydsBook*>(pGUIWindow_CurrentMenu.get()))->hintBeaconSlot(param);
            break;
        }

        case UIMSG_HintTownPortal: {
            if (pGUIWindow_CurrentMenu)
                (dynamic_cast<GUIWindow_TownPortalBook*>(pGUIWindow_CurrentMenu.get()))->hintTown(param);
            break;
        }

        default: {
            MM_WARNING("GameUI_handleHintMessage - Unhandled message type: {}", static_cast<int>(type));
            break;
        }
    }
}
