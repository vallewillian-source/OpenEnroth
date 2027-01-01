#pragma once

#include "Library/Geometry/Rect.h"
#include "Library/Geometry/Size.h"

/**
 * Geometry of the render layers for the current window.
 *
 * The interface is drawn in logical units, and the scene is drawn in window image pixels when the layers are active.
 */
struct FrameLayout {
    Sizei interfaceSize; // Logical units and the size of the interface layer.
    Sizei sceneSize;     // Size of the scene layer, equal to interfaceSize when not layered.
    Recti presentRect;   // Area of the window the frame is drawn to.
    Recti logicalRect;   // Logical area covering the window, with the classic interface core at 0..interfaceSize inside it.
    bool fullscreenHud = false; // Whether the world fills the window with the classic interface centered over it.
    float scale = 1.0f;  // Window pixels per logical unit in fullscreen_hud mode.

    [[nodiscard]] bool isLayered() const;

    /**
     * @param rect                      Rectangle in logical units.
     * @return                          Same rectangle in scene layer pixels.
     */
    [[nodiscard]] Recti toScene(const Recti &rect) const;

    /**
     * @param position                  Window position in pixels.
     * @return                          Position in logical units.
     */
    [[nodiscard]] Pointi toLogical(Pointi position) const;

    /**
     * @param position                  Position in logical units.
     * @return                          Window position in pixels.
     */
    [[nodiscard]] Pointi toWindow(Pointi position) const;

    /**
     * @param render                    Logical render size.
     * @param present                   Window size.
     * @param highResolutionScene       Whether high resolution scene rendering is enabled.
     * @param fullscreenHud             Whether the world fills the window with the classic interface centered over it.
     * @return                          Layout for the given sizes.
     */
    [[nodiscard]] static FrameLayout compute(Sizei render, Sizei present, bool highResolutionScene, bool fullscreenHud = false);
};
