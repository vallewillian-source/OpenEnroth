#pragma once

#include <span>

#include "Library/Color/Color.h"
#include "Library/Geometry/Rect.h"
#include "Library/Image/Image.h"

#include "HudLayout.h"
#include "HudPainter.h"

/**
 * One icon of the party effects strip.
 */
struct EffectsStripItem {
    const RgbaImage *image = nullptr; // Icon image to draw.
    Recti srcRect; // Source rectangle inside the icon image, such as one atlas cell.
    Color tint = Color(255, 255, 255); // Multiplicative tint for the icon, white for no tint.
};

/**
 * Draws the active party effect icons in a strip at the top left of a HudLayout.
 *
 * The strip has no frame of its own. Icons are drawn in caller order into the slots of the layout, and slots past
 * the caller count stay empty.
 */
class EffectsStripPanel {
 public:
    /**
     * @param layout                    Layout of the current frame.
     * @param items                     Active effect icons, in strip order.
     * @param target                    Panels layer that receives the draw calls.
     */
    void draw(const HudLayout &layout, std::span<const EffectsStripItem> items, HudDrawTarget &target);
};
