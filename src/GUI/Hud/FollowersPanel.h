#pragma once

#include <cstddef>
#include <span>

#include "Library/Geometry/Point.h"
#include "Library/Image/Image.h"

#include "HudLayout.h"
#include "HudPainter.h"

/**
 * State of one visible follower portrait frame.
 */
struct FollowerSlotView {
    const RgbaImage *portrait = nullptr; // Portrait image to draw inside the frame, or null to leave it empty.
    const RgbaImage *sacrificeFrame = nullptr; // Dark sacrifice animation frame drawn over the portrait, or null.
    bool highlighted = false; // Whether the cursor is over the frame or the hireling is in conversation.
};

/**
 * State of one follower scroll arrow.
 */
struct FollowerArrowView {
    bool enabled = false; // Whether there is a portrait to scroll to in this direction.
    bool highlighted = false; // Whether the cursor is over the enabled arrow.
};

/**
 * Region of the followers panel under a click.
 */
enum class FollowerHitKind : int {
    FOLLOWER_HIT_NONE = 0,
    FOLLOWER_HIT_PANEL,
    FOLLOWER_HIT_PORTRAIT,
    FOLLOWER_HIT_ARROW_UP,
    FOLLOWER_HIT_ARROW_DOWN,
};

/**
 * Result of hit testing a point against the followers panel.
 */
struct FollowerHit {
    FollowerHitKind kind = FollowerHitKind::FOLLOWER_HIT_NONE; // Region under the point.
    int slot = -1; // Visible portrait slot, 0 or 1 for a portrait hit.
};

/**
 * Draws the follower portraits and scroll arrows of a HudLayout.
 *
 * Positions and visibility come from the layout, and frames come from the shared HudSkin. Missing frames fall back to
 * the plain shapes of HudPainter.
 */
class FollowersPanel {
 public:
    /**
     * @param skin                      Decoded frames shared by the HUD panels.
     */
    explicit FollowersPanel(HudSkin &skin);

    /**
     * @param layout                    Layout of the current frame.
     * @param slots                     State of the visible follower portraits, in layout order.
     * @param up                        State of the scroll up arrow.
     * @param down                      State of the scroll down arrow.
     * @param target                    Panels layer that receives the draw calls.
     */
    void draw(const HudLayout &layout, std::span<const FollowerSlotView> slots, FollowerArrowView up,
              FollowerArrowView down, HudDrawTarget &target);

    /**
     * @param layout                    Layout of the current frame.
     * @param logical                   Point in logical click units.
     * @return                          Region and portrait slot under the point.
     */
    static FollowerHit hitTest(const HudLayout &layout, Pointi logical);

 private:
    HudSkin &_skin;
    bool _warnedMissingSkin = false;
};
