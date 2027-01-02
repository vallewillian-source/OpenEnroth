#pragma once

#include "Library/Geometry/Rect.h"
#include "Library/Geometry/Size.h"

/**
 * Identifies a HUD panel.
 */
enum class HudPanel : int {
    HUD_PANEL_STATUS = 0,
    HUD_PANEL_FOLLOWERS,
    HUD_PANEL_LIBRARY,
    HUD_PANEL_MINIMAP,
    HUD_PANEL_COUNT
};

/**
 * Visibility of each HUD panel.
 */
struct HudPanelVisibility {
    bool status = true;
    bool followers = true;
    bool library = true;
    bool minimap = true;
};

/**
 * Kind of internal screen open on top of the game, as far as the HUD layout cares.
 */
enum class HudInternalScreen : int {
    HUD_INTERNAL_SCREEN_NONE = 0, // No internal screen.
    HUD_INTERNAL_SCREEN_BOOK = 1, // Books use only the classic left page, so the right column stays visible.
    HUD_INTERNAL_SCREEN_RIGHT_PANEL = 2, // Dialogue, houses, character sheet with inventory and map transition.
};

/**
 * Inputs of the HUD layout for the current frame.
 */
struct HudLayoutInput {
    Sizei windowSize; // Window size in pixels.
    int partyMemberCount = 4; // Party members shown in the status panel, from 0 to 5.
    int followerCount = 0; // Followers of the party, at most two portraits are shown.
    HudPanelVisibility visible;
    HudInternalScreen screen = HudInternalScreen::HUD_INTERNAL_SCREEN_NONE;
};

/**
 * Rectangles of one HUD piece in the coordinate spaces used by the panels.
 *
 * `reference` is in the 1920x1080 art reference. `art` is in panels layer pixels, scaled from the reference and
 * anchored to the window. `logical` is in logical click units, where the classic 640x480 core is centered. A hidden
 * piece has empty rectangles in all three spaces.
 */
struct HudPieceRects {
    Recti reference;
    Recti art;
    Recti logical;
};

/**
 * Geometry of the fullscreen HUD panels for one frame.
 *
 * The layout is the single source of positions for panel drawing and click handling. At 1920x1080 the `reference` and
 * `art` rectangles equal the contract rectangles, while `logical` converts them to the logical click space.
 */
class HudLayout {
 public:
    /**
     * @param input                     Window size, party and follower counts, panel visibility and open screen.
     */
    explicit HudLayout(const HudLayoutInput &input);

    /**
     * @return                          Art scale from reference pixels to panels layer pixels.
     */
    [[nodiscard]] float scale() const;

    /**
     * @return                          Inputs this layout was built from.
     */
    [[nodiscard]] const HudLayoutInput &input() const;

    /**
     * @return                          Number of follower portraits laid out, from 0 to 2.
     */
    [[nodiscard]] int followerPortraitCount() const;

    /**
     * @param panel                     Panel to locate.
     * @return                          Rects of the panel, or empty rects when the panel is hidden.
     */
    [[nodiscard]] HudPieceRects panel(HudPanel panel) const;

    /**
     * @param panel                     Panel to query.
     * @return                          Whether the panel is shown in this layout, considering stored visibility,
     *                                  follower presence and collapse for the open internal screen.
     */
    [[nodiscard]] bool isPanelShown(HudPanel panel) const;

    /**
     * @param index                     Party member index, starting at 0 on the left.
     * @return                          Rects of the 184x200 status slot, or empty rects when not shown.
     */
    [[nodiscard]] HudPieceRects statusSlot(int index) const;

    /**
     * @param index                     Party member index, starting at 0 on the left.
     * @return                          Rects of the 118x158 portrait inside the status slot, or empty rects.
     */
    [[nodiscard]] HudPieceRects statusPortrait(int index) const;

    /**
     * @param index                     Visible follower index, starting at 0 from the top.
     * @return                          Rects of the 142x162 follower frame, or empty rects when not shown.
     */
    [[nodiscard]] HudPieceRects followerFrame(int index) const;

    /**
     * @param index                     Visible follower index, starting at 0 from the top.
     * @return                          Rects of the 126x146 follower portrait, or empty rects when not shown.
     */
    [[nodiscard]] HudPieceRects followerPortrait(int index) const;

    /**
     * @return                          Rects of the 68x28 follower scroll up arrow, or empty rects when not shown.
     */
    [[nodiscard]] HudPieceRects followerArrowUp() const;

    /**
     * @return                          Rects of the 68x28 follower scroll down arrow, or empty rects when not shown.
     */
    [[nodiscard]] HudPieceRects followerArrowDown() const;

    /**
     * @return                          Rects of the 216x10 library shelf under the books, or empty rects.
     */
    [[nodiscard]] HudPieceRects libraryShelf() const;

    /**
     * @param index                     Book index, from 0 on the left to 4.
     * @return                          Rects of the 40x112 library book, or empty rects when not shown.
     */
    [[nodiscard]] HudPieceRects libraryBook(int index) const;

    /**
     * @param index                     Book index, from 0 on the left to 4.
     * @return                          Rects of the 52x124 book highlight or notice overlay, or empty rects.
     */
    [[nodiscard]] HudPieceRects libraryBookOverlay(int index) const;

    /**
     * @return                          Rects of the 24x24 food icon, or empty rects when the library is hidden.
     */
    [[nodiscard]] HudPieceRects libraryFood() const;

    /**
     * @return                          Rects of the food counter text area, or empty rects when the library is hidden.
     */
    [[nodiscard]] HudPieceRects libraryFoodValue() const;

    /**
     * @return                          Rects of the 24x24 gold icon, or empty rects when the library is hidden.
     */
    [[nodiscard]] HudPieceRects libraryGold() const;

    /**
     * @return                          Rects of the gold counter text area, or empty rects when the library is hidden.
     */
    [[nodiscard]] HudPieceRects libraryGoldValue() const;

    /**
     * @param index                     Action button index, from 0 on the left to 3.
     * @return                          Rects of the 48x40 action button, or empty rects when the library is hidden.
     */
    [[nodiscard]] HudPieceRects libraryAction(int index) const;

    /**
     * @param index                     Action button index, from 0 on the left to 3.
     * @return                          Rects of the 32x32 action icon inside the button, or empty rects.
     */
    [[nodiscard]] HudPieceRects libraryActionIcon(int index) const;

    /**
     * @return                          Rects of the 137x117 logical minimap viewport inside the minimap panel, or
     *                                  empty rects when the panel is hidden.
     */
    [[nodiscard]] HudPieceRects minimapViewport() const;

    /**
     * @return                          Rects of the minimap zoom in button under the viewport, or empty rects.
     */
    [[nodiscard]] HudPieceRects minimapZoomIn() const;

    /**
     * @return                          Rects of the minimap zoom out button under the viewport, or empty rects.
     */
    [[nodiscard]] HudPieceRects minimapZoomOut() const;

    /**
     * @return                          Rects of the compass strip beside the zoom buttons, or empty rects.
     */
    [[nodiscard]] HudPieceRects minimapCompass() const;

    /**
     * @param index                     Effect icon index from the left, starting at 0. At most 18 icons are laid out.
     * @return                          Rects of one party effect slot in the top left strip, or empty rects.
     */
    [[nodiscard]] HudPieceRects partyEffectSlot(int index) const;

    /**
     * @return                          Rects of the text line strip just above the status panel, or empty rects when
     *                                  the status panel is hidden in this layout.
     */
    [[nodiscard]] HudPieceRects statusTextLine() const;

    /**
     * @param art                       Rectangle in panels layer pixels.
     * @return                          Same rectangle in logical click units.
     */
    [[nodiscard]] Recti toLogical(const Recti &art) const;

    /**
     * @return                          Classic 640x480 core in panels layer pixels, centered in the window.
     */
    [[nodiscard]] Recti classicCore() const;

 private:
    [[nodiscard]] HudPieceRects rectFromReference(const Recti &reference, bool rightAligned) const;
    [[nodiscard]] HudPieceRects panelSubRect(HudPanel panel, const Recti &relative) const;
    [[nodiscard]] HudPieceRects followerArrowAt(int arrowIndex) const;
    [[nodiscard]] bool isPanelShown(HudPanel panel, const Recti &art) const;
    [[nodiscard]] bool collapsesForScreen() const;

 private:
    HudLayoutInput _input;
    float _scale = 0.0f;
    int _followerPortraitCount = 0;
};
