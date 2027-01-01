#pragma once

#include <array>
#include <cstddef>
#include <utility>

#include "Engine/ModHooks/HudSkinSource.h"
#include "Library/Color/Color.h"
#include "Library/Image/Image.h"

/**
 * Colors of the HUD art direction palette.
 */
class HudPaletteTable {
 public:
    const Color Glass = Color(0x14, 0x23, 0x1A, 184); // #14231A at 72 percent alpha.
    const Color Moss = Color(0x2F, 0x4A, 0x36); // #2F4A36.
    const Color Sage = Color(0x7F, 0xA2, 0x87); // #7FA287.
    const Color Sprout = Color(0xB7, 0xD3, 0xA8); // #B7D3A8.
    const Color Ivory = Color(0xF1, 0xEA, 0xD0); // #F1EAD0.
    const Color Neutral = Color(0x5E, 0x6B, 0x60); // #5E6B60.
    const Color Green = Color(0x46, 0xC7, 0x48); // #46C748.
    const Color Yellow = Color(0xF2, 0xC5, 0x2E); // #F2C52E.
    const Color Red = Color(0xE0, 0x40, 0x2F); // #E0402F.
    const Color Mana = Color(0x3F, 0x7F, 0xE0); // #3F7FE0.
    const Color Notice = Color(0xF0, 0xA6, 0x3A); // #F0A63A.
};

inline constexpr HudPaletteTable hudPalette;

/**
 * Decoded HUD panel frames supplied by a `HudSkinSource`.
 *
 * Each frame is requested once and cached. A missing or invalid frame is remembered as failed, so the fallback shape
 * is used without asking again or warning again.
 */
class HudSkin {
 public:
    /**
     * @param source                    Frame supplier, or null when `[mods] hud_skin` is off.
     */
    explicit HudSkin(HudSkinSource *source = nullptr);
    virtual ~HudSkin() = default;

    /**
     * @param source                    Frame supplier, or null to draw only fallback shapes.
     */
    void setSource(HudSkinSource *source);

    /**
     * @return                          Frame supplier, or null when no skin package is active.
     */
    [[nodiscard]] HudSkinSource *source() const;

    /**
     * @param piece                     Frame to get.
     * @return                          Decoded frame at the contract size, or null to draw the fallback shape.
     */
    [[nodiscard]] const RgbaImage *image(HudPiece piece);

 private:
    struct Entry {
        bool requested = false;
        RgbaImage image;
    };

 private:
    HudSkinSource *_source = nullptr;
    std::array<Entry, static_cast<size_t>(std::to_underlying(HudPiece::HUD_PIECE_COUNT))> _entries{};
};
