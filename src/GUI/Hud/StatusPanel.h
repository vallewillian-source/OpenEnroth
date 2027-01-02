#pragma once

#include <array>
#include <cstddef>
#include <span>

#include "Library/Color/Color.h"
#include "Library/Geometry/Rect.h"
#include "Library/Image/Image.h"

#include "HudLayout.h"
#include "HudPainter.h"

/**
 * State of one status slot drawn by StatusPanel.
 */
struct StatusSlotView {
    const RgbaImage *portrait = nullptr; // Portrait frame to draw inside the slot, or null to leave it empty.
    Color portraitTint = Color(255, 255, 255); // Multiplicative tint for the portrait, white for no tint.
    HudPiece ring = HudPiece::HUD_PIECE_STATUS_SLOT_ANEL_NEUTRO; // Ring piece drawn over the portrait.
    bool selected = false; // Whether the slot belongs to the active character.
    HudPiece healthBar = HudPiece::HUD_PIECE_STATUS_BARRA_VIDA_VERDE; // Life bar piece for the current state.
    float healthFraction = 0.0f; // Filled fraction of the life bar, 0 to hide it.
    float manaFraction = 0.0f; // Filled fraction of the mana bar, 0 to hide it.
    std::array<bool, 4> effects = {}; // Active icons in contract order: blessing, preservation, hammerhands, pain reflection.
};

/**
 * Draws the status panel frames for the party slots of a HudLayout.
 *
 * Positions and visibility come from the layout, and frames come from the shared HudSkin. Missing frames fall back to
 * the plain shapes of HudPainter.
 */
class StatusPanel {
 public:
    /**
     * @param skin                      Decoded frames shared by the HUD panels.
     */
    explicit StatusPanel(HudSkin &skin);

    /**
     * @param layout                    Layout of the current frame.
     * @param slots                     State of the party slots, in layout order.
     * @param target                    Panels layer that receives the draw calls.
     */
    void draw(const HudLayout &layout, std::span<const StatusSlotView> slots, HudDrawTarget &target);

    /**
     * @param layout                    Layout of the current frame.
     * @param logical                   Point in logical click units.
     * @return                          Party member index under the point, or -1.
     */
    static int slotAt(const HudLayout &layout, Pointi logical);

    /**
     * @param layout                    Layout of the current frame.
     * @param index                     Party member index.
     * @return                          Life bar rectangle in logical click units, or an empty rectangle.
     */
    static Recti healthBarRect(const HudLayout &layout, int index);

    /**
     * @param layout                    Layout of the current frame.
     * @param index                     Party member index.
     * @return                          Mana bar rectangle in logical click units, or an empty rectangle.
     */
    static Recti manaBarRect(const HudLayout &layout, int index);

 private:
    HudSkin &_skin;
    bool _warnedMissingSkin = false;
};
