#pragma once

#include "Library/Geometry/Point.h"
#include "Library/Geometry/Rect.h"
#include "Library/Image/Image.h"

#include "HudLayout.h"
#include "HudPainter.h"

/**
 * Images drawn by MinimapPanel for one frame.
 */
struct MinimapPanelView {
    const RgbaImage *minimap = nullptr; // Rendered minimap image for the viewport, or null to leave it empty.
    const RgbaImage *compass = nullptr; // Compass strip image, or null to skip the strip.
    Recti compassSrc; // Source window of the compass strip, sliding with the view yaw.
    const RgbaImage *zoomIn = nullptr; // Zoom in button icon.
    const RgbaImage *zoomOut = nullptr; // Zoom out button icon.
    bool zoomInHighlighted = false; // Whether the cursor is over the zoom in button.
    bool zoomOutHighlighted = false; // Whether the cursor is over the zoom out button.
};

/**
 * Region of the minimap panel under a click.
 */
enum class MinimapHitKind : int {
    MINIMAP_HIT_NONE = 0,
    MINIMAP_HIT_PANEL,
    MINIMAP_HIT_VIEWPORT,
    MINIMAP_HIT_ZOOM_IN,
    MINIMAP_HIT_ZOOM_OUT,
};

/**
 * Result of hit testing a point against the minimap panel.
 */
struct MinimapHit {
    MinimapHitKind kind = MinimapHitKind::MINIMAP_HIT_NONE; // Region under the point.
};

/**
 * Draws the minimap panel of a HudLayout over the library panel frame.
 *
 * Positions and visibility come from the layout, and the panel frame comes from the shared HudSkin. The minimap
 * image itself is rendered by the caller. Missing frames fall back to the plain shapes of HudPainter.
 */
class MinimapPanel {
 public:
    /**
     * @param skin                      Decoded frames shared by the HUD panels.
     */
    explicit MinimapPanel(HudSkin &skin);

    /**
     * @param layout                    Layout of the current frame.
     * @param view                      Images to draw inside the panel.
     * @param target                    Panels layer that receives the draw calls.
     */
    void draw(const HudLayout &layout, const MinimapPanelView &view, HudDrawTarget &target);

    /**
     * @param layout                    Layout of the current frame.
     * @param logical                   Point in logical click units.
     * @return                          Region under the point.
     */
    static MinimapHit hitTest(const HudLayout &layout, Pointi logical);

 private:
    HudSkin &_skin;
    bool _warnedMissingSkin = false;
};
