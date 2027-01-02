#pragma once

#include <array>
#include <cstddef>
#include <string_view>
#include <utility>

#include "Library/Geometry/Size.h"
#include "Library/Image/Image.h"

/**
 * Identifies one image of the main menu art contract.
 */
enum class MenuPiece : int {
    MENU_PIECE_BACKGROUND = 0,
    MENU_PIECE_FOLIAGE,
    MENU_PIECE_VIGNETTE,
    MENU_PIECE_LOGO,
    MENU_PIECE_PETAL_1,
    MENU_PIECE_PETAL_2,
    MENU_PIECE_PETAL_3,
    MENU_PIECE_BUTTON_NEW_GAME_NORMAL,
    MENU_PIECE_BUTTON_NEW_GAME_SELECTED,
    MENU_PIECE_BUTTON_NEW_GAME_PRESSED,
    MENU_PIECE_BUTTON_LOAD_GAME_NORMAL,
    MENU_PIECE_BUTTON_LOAD_GAME_SELECTED,
    MENU_PIECE_BUTTON_LOAD_GAME_PRESSED,
    MENU_PIECE_BUTTON_CREDITS_NORMAL,
    MENU_PIECE_BUTTON_CREDITS_SELECTED,
    MENU_PIECE_BUTTON_CREDITS_PRESSED,
    MENU_PIECE_BUTTON_EXIT_GAME_NORMAL,
    MENU_PIECE_BUTTON_EXIT_GAME_SELECTED,
    MENU_PIECE_BUTTON_EXIT_GAME_PRESSED,
    MENU_PIECE_COUNT
};

/**
 * Main menu option in display order, from top to bottom.
 */
enum class MenuOption : int {
    MENU_OPTION_NEW_GAME = 0,
    MENU_OPTION_LOAD_GAME,
    MENU_OPTION_CREDITS,
    MENU_OPTION_EXIT_GAME,
    MENU_OPTION_COUNT
};

/**
 * Visual state of a main menu option. Each state is a complete button image with flower, background and label.
 */
enum class MenuButtonState : int {
    MENU_BUTTON_STATE_NORMAL = 0,
    MENU_BUTTON_STATE_SELECTED,
    MENU_BUTTON_STATE_PRESSED,
    MENU_BUTTON_STATE_COUNT
};

/**
 * Contract of one main menu image.
 */
struct MenuPieceInfo {
    std::string_view fileName; // File name inside the package `menu` folder.
    Sizei size; // Exact pixel size of the PNG.
};

/**
 * Fixed contract of the 19 main menu images.
 */
inline constexpr auto menuPieceTable = std::to_array<MenuPieceInfo>({
    {"menu_fundo.png", {1920, 1080}},
    {"menu_folhagem.png", {1984, 1116}},
    {"menu_vinheta.png", {1920, 1080}},
    {"menu_logo_1567.png", {675, 450}},
    {"menu_petala_1.png", {32, 32}},
    {"menu_petala_2.png", {32, 32}},
    {"menu_petala_3.png", {32, 32}},
    {"menu_botao_novo_normal.png", {450, 90}},
    {"menu_botao_novo_selecionado.png", {450, 90}},
    {"menu_botao_novo_pressionado.png", {450, 90}},
    {"menu_botao_carregar_normal.png", {450, 90}},
    {"menu_botao_carregar_selecionado.png", {450, 90}},
    {"menu_botao_carregar_pressionado.png", {450, 90}},
    {"menu_botao_creditos_normal.png", {450, 90}},
    {"menu_botao_creditos_selecionado.png", {450, 90}},
    {"menu_botao_creditos_pressionado.png", {450, 90}},
    {"menu_botao_sair_normal.png", {450, 90}},
    {"menu_botao_sair_selecionado.png", {450, 90}},
    {"menu_botao_sair_pressionado.png", {450, 90}},
});
static_assert(menuPieceTable.size() == static_cast<size_t>(std::to_underlying(MenuPiece::MENU_PIECE_COUNT)));

/**
 * @param piece                         Image to look up.
 * @return                              File name and exact size of the image.
 */
constexpr const MenuPieceInfo &menuPieceInfo(MenuPiece piece) {
    return menuPieceTable[std::to_underlying(piece)];
}

/**
 * @param option                        Main menu option.
 * @param state                         Visual state of the option.
 * @return                              Button image for the option in the given state.
 */
constexpr MenuPiece menuButtonPiece(MenuOption option, MenuButtonState state) {
    return static_cast<MenuPiece>(
        std::to_underlying(MenuPiece::MENU_PIECE_BUTTON_NEW_GAME_NORMAL) +
        std::to_underlying(option) * std::to_underlying(MenuButtonState::MENU_BUTTON_STATE_COUNT) +
        std::to_underlying(state));
}

/**
 * Supplies the main menu images defined by the art contract.
 *
 * Implemented by the mods. The engine holds a pointer that is null when no package module is enabled. Each image is an
 * 8-bit RGBA PNG with straight alpha and the exact size in `menuPieceTable`.
 */
class MenuSkinSource {
 public:
    virtual ~MenuSkinSource() = default;

    /**
     * Loads one main menu image.
     *
     * A missing, unreadable, wrong-format or wrong-size image logs one warning and returns an empty image. The failure
     * is remembered, so asking for the same image again does not warn again.
     *
     * @param piece                     Image to load.
     * @return                          Image of the exact contract size, or an empty image to draw the fallback.
     */
    virtual RgbaImage loadPiece(MenuPiece piece) = 0;
};
