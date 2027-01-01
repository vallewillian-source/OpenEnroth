#pragma once

#include <array>
#include <cstddef>
#include <string_view>
#include <utility>

#include "Library/Geometry/Size.h"
#include "Library/Image/Image.h"

/**
 * Identifies one HUD panel frame of the art contract.
 *
 * Values follow the contract group order: status, followers and library.
 */
enum class HudPiece : int {
    HUD_PIECE_STATUS_SLOT_BASE = 0,
    HUD_PIECE_STATUS_SLOT_ANEL_NEUTRO,
    HUD_PIECE_STATUS_SLOT_ANEL_VERDE,
    HUD_PIECE_STATUS_SLOT_ANEL_AMARELO,
    HUD_PIECE_STATUS_SLOT_ANEL_VERMELHO,
    HUD_PIECE_STATUS_SLOT_SELECAO,
    HUD_PIECE_STATUS_BARRA_VIDA_VERDE,
    HUD_PIECE_STATUS_BARRA_VIDA_AMARELA,
    HUD_PIECE_STATUS_BARRA_VIDA_VERMELHA,
    HUD_PIECE_STATUS_BARRA_MANA,
    HUD_PIECE_STATUS_EFEITO_BENCAO,
    HUD_PIECE_STATUS_EFEITO_PRESERVACAO,
    HUD_PIECE_STATUS_EFEITO_MAOS_MARTELO,
    HUD_PIECE_STATUS_EFEITO_REFLEXO_DOR,
    HUD_PIECE_COMP_PAINEL,
    HUD_PIECE_COMP_MOLDURA_NORMAL,
    HUD_PIECE_COMP_MOLDURA_SELECIONADO,
    HUD_PIECE_COMP_SETA_CIMA_NORMAL,
    HUD_PIECE_COMP_SETA_CIMA_SELECIONADO,
    HUD_PIECE_COMP_SETA_CIMA_DESABILITADO,
    HUD_PIECE_COMP_SETA_BAIXO_NORMAL,
    HUD_PIECE_COMP_SETA_BAIXO_SELECIONADO,
    HUD_PIECE_COMP_SETA_BAIXO_DESABILITADO,
    HUD_PIECE_BIB_PAINEL,
    HUD_PIECE_BIB_GALHO,
    HUD_PIECE_BIB_LIVRO_MISSOES,
    HUD_PIECE_BIB_LIVRO_ANOTACOES,
    HUD_PIECE_BIB_LIVRO_MAPAS,
    HUD_PIECE_BIB_LIVRO_CALENDARIO,
    HUD_PIECE_BIB_LIVRO_HISTORIA,
    HUD_PIECE_BIB_LIVRO_SELECIONADO,
    HUD_PIECE_BIB_LIVRO_AVISO,
    HUD_PIECE_BIB_BOTAO_NORMAL,
    HUD_PIECE_BIB_BOTAO_SELECIONADO,
    HUD_PIECE_BIB_BOTAO_DESABILITADO,
    HUD_PIECE_BIB_ICONE_MAGIAS,
    HUD_PIECE_BIB_ICONE_DESCANSAR,
    HUD_PIECE_BIB_ICONE_REFERENCIA,
    HUD_PIECE_BIB_ICONE_OPCOES,
    HUD_PIECE_BIB_ICONE_COMIDA,
    HUD_PIECE_BIB_ICONE_OURO,
    HUD_PIECE_COUNT
};

/**
 * Contract of one HUD panel frame.
 */
struct HudPieceInfo {
    std::string_view fileName; // File name inside the package `hud` folder.
    Sizei size; // Exact pixel size of the PNG.
    int nineSliceMargin = 0; // Source margin on every side in pixels, 0 for a fixed piece.
};

/**
 * Fixed contract of the 41 HUD panel frames.
 *
 * `ui_comp_painel.png` and `ui_bib_painel.png` are the only nine-slice frames. Their 40 px margin means no use may be
 * smaller than 80 px on a side.
 */
inline constexpr auto hudPieceTable = std::to_array<HudPieceInfo>({
    {"ui_status_slot_base.png", {184, 200}},
    {"ui_status_slot_anel_neutro.png", {184, 200}},
    {"ui_status_slot_anel_verde.png", {184, 200}},
    {"ui_status_slot_anel_amarelo.png", {184, 200}},
    {"ui_status_slot_anel_vermelho.png", {184, 200}},
    {"ui_status_slot_selecao.png", {184, 200}},
    {"ui_status_barra_vida_verde.png", {10, 140}},
    {"ui_status_barra_vida_amarela.png", {10, 140}},
    {"ui_status_barra_vida_vermelha.png", {10, 140}},
    {"ui_status_barra_mana.png", {10, 140}},
    {"ui_status_efeito_bencao.png", {28, 28}},
    {"ui_status_efeito_preservacao.png", {28, 28}},
    {"ui_status_efeito_maos_martelo.png", {28, 28}},
    {"ui_status_efeito_reflexo_dor.png", {28, 28}},
    {"ui_comp_painel.png", {128, 128}, 40},
    {"ui_comp_moldura_normal.png", {142, 162}},
    {"ui_comp_moldura_selecionado.png", {142, 162}},
    {"ui_comp_seta_cima_normal.png", {68, 28}},
    {"ui_comp_seta_cima_selecionado.png", {68, 28}},
    {"ui_comp_seta_cima_desabilitado.png", {68, 28}},
    {"ui_comp_seta_baixo_normal.png", {68, 28}},
    {"ui_comp_seta_baixo_selecionado.png", {68, 28}},
    {"ui_comp_seta_baixo_desabilitado.png", {68, 28}},
    {"ui_bib_painel.png", {128, 128}, 40},
    {"ui_bib_galho.png", {216, 10}},
    {"ui_bib_livro_missoes.png", {40, 112}},
    {"ui_bib_livro_anotacoes.png", {40, 112}},
    {"ui_bib_livro_mapas.png", {40, 112}},
    {"ui_bib_livro_calendario.png", {40, 112}},
    {"ui_bib_livro_historia.png", {40, 112}},
    {"ui_bib_livro_selecionado.png", {52, 124}},
    {"ui_bib_livro_aviso.png", {52, 124}},
    {"ui_bib_botao_normal.png", {48, 40}},
    {"ui_bib_botao_selecionado.png", {48, 40}},
    {"ui_bib_botao_desabilitado.png", {48, 40}},
    {"ui_bib_icone_magias.png", {32, 32}},
    {"ui_bib_icone_descansar.png", {32, 32}},
    {"ui_bib_icone_referencia.png", {32, 32}},
    {"ui_bib_icone_opcoes.png", {32, 32}},
    {"ui_bib_icone_comida.png", {24, 24}},
    {"ui_bib_icone_ouro.png", {24, 24}},
});
static_assert(hudPieceTable.size() == static_cast<size_t>(std::to_underlying(HudPiece::HUD_PIECE_COUNT)));

/**
 * @param piece                         Frame to look up.
 * @return                              File name, exact size and nine-slice margin of the frame.
 */
constexpr const HudPieceInfo &hudPieceInfo(HudPiece piece) {
    return hudPieceTable[std::to_underlying(piece)];
}

/**
 * Supplies the HUD panel frames defined by the art contract.
 *
 * Implemented by the mods. The engine holds a pointer that is null when `[mods] hud_skin` is off. Each frame is an
 * 8-bit RGBA PNG with straight alpha and the exact size in `hudPieceTable`.
 */
class HudSkinSource {
 public:
    virtual ~HudSkinSource() = default;

    /**
     * Loads one HUD panel frame.
     *
     * A missing, unreadable, wrong-format or wrong-size frame logs one warning and returns an empty image. The failure
     * is remembered, so asking for the same frame again does not warn again.
     *
     * @param piece                     Frame to load.
     * @return                          Image of the exact contract size, or an empty image to draw the fallback.
     */
    virtual RgbaImage loadPiece(HudPiece piece) = 0;
};
