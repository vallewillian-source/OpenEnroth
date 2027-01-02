#include "StatusPanel.h"

#include <algorithm>
#include <cmath>

#include "Library/Logger/Logger.h"

using enum HudPiece;

static constexpr int slotReferenceWidth = 184;
static constexpr int slotReferenceHeight = 200;
static constexpr int healthBarX = 5;
static constexpr int manaBarX = 169;
static constexpr int barY = 30;
static constexpr int barWidth = 10;
static constexpr int barHeight = 140;
static constexpr int effectY = 162;
static constexpr int effectFirstX = 36;
static constexpr int effectStep = 28;
static constexpr int effectSize = 28;

static constexpr std::array<HudPiece, 4> effectPieces = {{
    HUD_PIECE_STATUS_EFEITO_BENCAO,
    HUD_PIECE_STATUS_EFEITO_PRESERVACAO,
    HUD_PIECE_STATUS_EFEITO_MAOS_MARTELO,
    HUD_PIECE_STATUS_EFEITO_REFLEXO_DOR,
}};

static Recti slotPartArt(const HudLayout &layout, int index, int offsetX, int offsetY, int width, int height) {
    const HudPieceRects slot = layout.statusSlot(index);
    if (slot.art.isEmpty())
        return {};

    const int x = slot.art.x + static_cast<int>(std::lround(static_cast<double>(offsetX) * slot.art.w / slotReferenceWidth));
    const int y = slot.art.y + static_cast<int>(std::lround(static_cast<double>(offsetY) * slot.art.h / slotReferenceHeight));
    const int w = static_cast<int>(std::lround(static_cast<double>(width) * slot.art.w / slotReferenceWidth));
    const int h = static_cast<int>(std::lround(static_cast<double>(height) * slot.art.h / slotReferenceHeight));
    return Recti(x, y, w, h);
}

StatusPanel::StatusPanel(HudSkin &skin) : _skin(skin) {}

void StatusPanel::draw(const HudLayout &layout, std::span<const StatusSlotView> slots, HudDrawTarget &target) {
    if (!_warnedMissingSkin && !_skin.source()) {
        MM_WARNING("HUD skin is disabled, so the status panel uses fallback shapes.");
        _warnedMissingSkin = true;
    }

    HudPainter painter(_skin, target);
    const int count = std::min<int>(slots.size(), layout.input().partyMemberCount);
    for (int i = 0; i < count; ++i) {
        const HudPieceRects slot = layout.statusSlot(i);
        if (slot.art.isEmpty())
            continue;

        const HudPieceRects portrait = layout.statusPortrait(i);
        const StatusSlotView &view = slots[i];
        painter.drawFixed(HUD_PIECE_STATUS_SLOT_BASE, slot.art);

        if (view.healthFraction > 0.0f)
            painter.drawClippedBar(view.healthBar, slotPartArt(layout, i, healthBarX, barY, barWidth, barHeight), view.healthFraction);
        if (view.manaFraction > 0.0f)
            painter.drawClippedBar(HUD_PIECE_STATUS_BARRA_MANA, slotPartArt(layout, i, manaBarX, barY, barWidth, barHeight), view.manaFraction);

        if (view.portrait && !portrait.art.isEmpty()) {
            target.drawImage(*view.portrait, Recti(0, 0, view.portrait->width(), view.portrait->height()), portrait.art, view.portraitTint);
        }

        painter.drawFixed(view.ring, slot.art);
        if (view.selected)
            painter.drawFixed(HUD_PIECE_STATUS_SLOT_SELECAO, slot.art);

        for (size_t effect = 0; effect < effectPieces.size(); effect++) {
            if (!view.effects[effect])
                continue;
            const int effectX = effectFirstX + static_cast<int>(effect) * effectStep;
            painter.drawFixed(effectPieces[effect], slotPartArt(layout, i, effectX, effectY, effectSize, effectSize));
        }
    }
}

int StatusPanel::slotAt(const HudLayout &layout, Pointi logical) {
    for (int i = 0; i < layout.input().partyMemberCount; ++i) {
        const HudPieceRects slot = layout.statusSlot(i);
        if (!slot.logical.isEmpty() && slot.logical.contains(logical))
            return i;
    }
    return -1;
}

Recti StatusPanel::healthBarRect(const HudLayout &layout, int index) {
    return layout.toLogical(slotPartArt(layout, index, healthBarX, barY, barWidth, barHeight));
}

Recti StatusPanel::manaBarRect(const HudLayout &layout, int index) {
    return layout.toLogical(slotPartArt(layout, index, manaBarX, barY, barWidth, barHeight));
}
