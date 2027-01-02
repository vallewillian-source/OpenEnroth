#include "FollowersPanel.h"

#include <algorithm>

#include "Library/Logger/Logger.h"

using enum HudPiece;

FollowersPanel::FollowersPanel(HudSkin &skin) : _skin(skin) {}

void FollowersPanel::draw(const HudLayout &layout, std::span<const FollowerSlotView> slots, FollowerArrowView up,
                          FollowerArrowView down, HudDrawTarget &target) {
    if (!_warnedMissingSkin && !_skin.source()) {
        MM_WARNING("HUD skin is disabled, so the followers panel uses fallback shapes.");
        _warnedMissingSkin = true;
    }

    const HudPieceRects panel = layout.panel(HudPanel::HUD_PANEL_FOLLOWERS);
    if (panel.art.isEmpty())
        return;

    HudPainter painter(_skin, target);
    painter.drawNineSlice(HUD_PIECE_COMP_PAINEL, panel.art, layout.scale());

    const int count = std::min<int>(slots.size(), layout.followerPortraitCount());
    for (int i = 0; i < count; ++i) {
        const FollowerSlotView &view = slots[i];
        const HudPieceRects portrait = layout.followerPortrait(i);
        if (!portrait.art.isEmpty()) {
            if (view.portrait)
                target.drawImage(*view.portrait, Recti(0, 0, view.portrait->width(), view.portrait->height()),
                                 portrait.art, Color(255, 255, 255));
            if (view.sacrificeFrame)
                target.drawImage(*view.sacrificeFrame,
                                 Recti(0, 0, view.sacrificeFrame->width(), view.sacrificeFrame->height()),
                                 portrait.art, Color(255, 255, 255));
        }

        const HudPieceRects frame = layout.followerFrame(i);
        painter.drawFixed(view.highlighted ? HUD_PIECE_COMP_MOLDURA_SELECIONADO : HUD_PIECE_COMP_MOLDURA_NORMAL,
                          frame.art);
    }

    auto drawArrow = [&](const HudPieceRects &arrow, HudPiece normal, HudPiece selected, HudPiece disabled,
                         FollowerArrowView state) {
        if (arrow.art.isEmpty())
            return;

        HudPiece piece = normal;
        if (!state.enabled) {
            piece = disabled;
        } else if (state.highlighted) {
            piece = selected;
        }
        painter.drawFixed(piece, arrow.art);
    };
    drawArrow(layout.followerArrowUp(), HUD_PIECE_COMP_SETA_CIMA_NORMAL, HUD_PIECE_COMP_SETA_CIMA_SELECIONADO,
              HUD_PIECE_COMP_SETA_CIMA_DESABILITADO, up);
    drawArrow(layout.followerArrowDown(), HUD_PIECE_COMP_SETA_BAIXO_NORMAL, HUD_PIECE_COMP_SETA_BAIXO_SELECIONADO,
              HUD_PIECE_COMP_SETA_BAIXO_DESABILITADO, down);
}

FollowerHit FollowersPanel::hitTest(const HudLayout &layout, Pointi logical) {
    const HudPieceRects panel = layout.panel(HudPanel::HUD_PANEL_FOLLOWERS);
    if (panel.logical.isEmpty() || !panel.logical.contains(logical))
        return {};

    for (int i = 0; i < layout.followerPortraitCount(); ++i) {
        const HudPieceRects frame = layout.followerFrame(i);
        if (!frame.logical.isEmpty() && frame.logical.contains(logical))
            return {FollowerHitKind::FOLLOWER_HIT_PORTRAIT, i};
    }

    const HudPieceRects up = layout.followerArrowUp();
    if (!up.logical.isEmpty() && up.logical.contains(logical))
        return {FollowerHitKind::FOLLOWER_HIT_ARROW_UP, -1};

    const HudPieceRects down = layout.followerArrowDown();
    if (!down.logical.isEmpty() && down.logical.contains(logical))
        return {FollowerHitKind::FOLLOWER_HIT_ARROW_DOWN, -1};

    return {FollowerHitKind::FOLLOWER_HIT_PANEL, -1};
}
