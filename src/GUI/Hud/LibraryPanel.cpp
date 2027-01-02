#include "LibraryPanel.h"

#include <algorithm>
#include <array>

#include "Library/Logger/Logger.h"

using enum HudPiece;

static constexpr std::array<HudPiece, LibraryPanel::BOOK_COUNT> bookPieces = {{
    HUD_PIECE_BIB_LIVRO_MISSOES,
    HUD_PIECE_BIB_LIVRO_ANOTACOES,
    HUD_PIECE_BIB_LIVRO_MAPAS,
    HUD_PIECE_BIB_LIVRO_CALENDARIO,
    HUD_PIECE_BIB_LIVRO_HISTORIA,
}};

static constexpr std::array<HudPiece, LibraryPanel::ACTION_COUNT> actionIcons = {{
    HUD_PIECE_BIB_ICONE_MAGIAS,
    HUD_PIECE_BIB_ICONE_DESCANSAR,
    HUD_PIECE_BIB_ICONE_REFERENCIA,
    HUD_PIECE_BIB_ICONE_OPCOES,
}};

LibraryPanel::LibraryPanel(HudSkin &skin) : _skin(skin) {}

void LibraryPanel::draw(const HudLayout &layout, std::span<const LibraryBookView> books,
                        std::span<const LibraryActionView> actions, HudDrawTarget &target) {
    if (!_warnedMissingSkin && !_skin.source()) {
        MM_WARNING("HUD skin is disabled, so the library panel uses fallback shapes.");
        _warnedMissingSkin = true;
    }

    const HudPieceRects panel = layout.panel(HudPanel::HUD_PANEL_LIBRARY);
    if (panel.art.isEmpty())
        return;

    HudPainter painter(_skin, target);
    painter.drawNineSlice(HUD_PIECE_BIB_PAINEL, panel.art, layout.scale());
    painter.drawFixed(HUD_PIECE_BIB_GALHO, layout.libraryShelf().art);

    const int bookCount = std::min<int>(books.size(), BOOK_COUNT);
    for (int i = 0; i < bookCount; ++i) {
        painter.drawFixed(bookPieces[i], layout.libraryBook(i).art);
        if (books[i].selected)
            painter.drawFixed(HUD_PIECE_BIB_LIVRO_SELECIONADO, layout.libraryBookOverlay(i).art);
        if (books[i].notice)
            painter.drawFixed(HUD_PIECE_BIB_LIVRO_AVISO, layout.libraryBookOverlay(i).art);
    }

    painter.drawFixed(HUD_PIECE_BIB_ICONE_COMIDA, layout.libraryFood().art);
    painter.drawFixed(HUD_PIECE_BIB_ICONE_OURO, layout.libraryGold().art);

    const int actionCount = std::min<int>(actions.size(), ACTION_COUNT);
    for (int i = 0; i < actionCount; ++i) {
        HudPiece button = HUD_PIECE_BIB_BOTAO_NORMAL;
        if (actions[i].disabled) {
            button = HUD_PIECE_BIB_BOTAO_DESABILITADO;
        } else if (actions[i].highlighted) {
            button = HUD_PIECE_BIB_BOTAO_SELECIONADO;
        }
        painter.drawFixed(button, layout.libraryAction(i).art);
        painter.drawFixed(actionIcons[i], layout.libraryActionIcon(i).art);
    }
}

LibraryHit LibraryPanel::hitTest(const HudLayout &layout, Pointi logical) {
    const HudPieceRects panel = layout.panel(HudPanel::HUD_PANEL_LIBRARY);
    if (panel.logical.isEmpty() || !panel.logical.contains(logical))
        return {};

    for (int i = 0; i < BOOK_COUNT; ++i) {
        const HudPieceRects book = layout.libraryBook(i);
        if (!book.logical.isEmpty() && book.logical.contains(logical))
            return {LibraryHitKind::LIBRARY_HIT_BOOK, i};
    }

    for (int i = 0; i < ACTION_COUNT; ++i) {
        const HudPieceRects action = layout.libraryAction(i);
        if (!action.logical.isEmpty() && action.logical.contains(logical))
            return {LibraryHitKind::LIBRARY_HIT_ACTION, i};
    }

    const HudPieceRects food = layout.libraryFood();
    const HudPieceRects foodValue = layout.libraryFoodValue();
    if ((!food.logical.isEmpty() && food.logical.contains(logical)) ||
        (!foodValue.logical.isEmpty() && foodValue.logical.contains(logical))) {
        return {LibraryHitKind::LIBRARY_HIT_FOOD, -1};
    }

    const HudPieceRects gold = layout.libraryGold();
    const HudPieceRects goldValue = layout.libraryGoldValue();
    if ((!gold.logical.isEmpty() && gold.logical.contains(logical)) ||
        (!goldValue.logical.isEmpty() && goldValue.logical.contains(logical))) {
        return {LibraryHitKind::LIBRARY_HIT_GOLD, -1};
    }

    return {LibraryHitKind::LIBRARY_HIT_PANEL, -1};
}
