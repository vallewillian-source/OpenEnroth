#include "EffectsStripPanel.h"

void EffectsStripPanel::draw(const HudLayout &layout, std::span<const EffectsStripItem> items, HudDrawTarget &target) {
    for (size_t i = 0; i < items.size(); ++i) {
        const EffectsStripItem &item = items[i];
        if (!item.image || item.srcRect.isEmpty())
            continue;

        const HudPieceRects slot = layout.partyEffectSlot(static_cast<int>(i));
        if (slot.art.isEmpty())
            continue;

        target.drawImage(*item.image, item.srcRect, slot.art, item.tint);
    }
}
