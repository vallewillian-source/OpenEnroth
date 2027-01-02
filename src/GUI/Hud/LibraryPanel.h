#pragma once

#include <cstddef>
#include <span>

#include "Library/Geometry/Point.h"

#include "HudLayout.h"
#include "HudPainter.h"

/**
 * State of one library book.
 */
struct LibraryBookView {
    bool selected = false; // Whether the cursor is over the book or the book is open.
    bool notice = false; // Whether the new entry notice is flashing over the book.
};

/**
 * State of one library action button.
 */
struct LibraryActionView {
    bool highlighted = false; // Whether the cursor is over the button.
    bool disabled = false; // Whether the action is unavailable.
};

/**
 * Region of the library panel under a click.
 */
enum class LibraryHitKind : int {
    LIBRARY_HIT_NONE = 0,
    LIBRARY_HIT_PANEL,
    LIBRARY_HIT_BOOK,
    LIBRARY_HIT_ACTION,
    LIBRARY_HIT_FOOD,
    LIBRARY_HIT_GOLD,
};

/**
 * Result of hit testing a point against the library panel.
 */
struct LibraryHit {
    LibraryHitKind kind = LibraryHitKind::LIBRARY_HIT_NONE; // Region under the point.
    int index = -1; // Book or action index for book and action hits.
};

/**
 * Draws the library books, shelf, action buttons, food and gold icons of a HudLayout.
 *
 * Positions and visibility come from the layout, and frames come from the shared HudSkin. Missing frames fall back to
 * the plain shapes of HudPainter. The food and gold values are drawn by the caller on the interface layer.
 */
class LibraryPanel {
 public:
    static constexpr int BOOK_COUNT = 5;
    static constexpr int ACTION_COUNT = 4;

    /**
     * @param skin                      Decoded frames shared by the HUD panels.
     */
    explicit LibraryPanel(HudSkin &skin);

    /**
     * @param layout                    Layout of the current frame.
     * @param books                     State of the five books, from left to right.
     * @param actions                   State of the four action buttons, from left to right.
     * @param target                    Panels layer that receives the draw calls.
     */
    void draw(const HudLayout &layout, std::span<const LibraryBookView> books,
              std::span<const LibraryActionView> actions, HudDrawTarget &target);

    /**
     * @param layout                    Layout of the current frame.
     * @param logical                   Point in logical click units.
     * @return                          Region and item index under the point.
     */
    static LibraryHit hitTest(const HudLayout &layout, Pointi logical);

 private:
    HudSkin &_skin;
    bool _warnedMissingSkin = false;
};
