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

    [[nodiscard]] bool isLayered() const;

    /**
     * @param rect                      Rectangle in logical units.
     * @return                          Same rectangle in scene layer pixels.
     */
    [[nodiscard]] Recti toScene(const Recti &rect) const;

    /**
     * @param render                    Logical render size.
     * @param present                   Window size.
     * @param highResolutionScene       Whether high resolution scene rendering is enabled.
     * @return                          Layout for the given sizes.
     */
    [[nodiscard]] static FrameLayout compute(Sizei render, Sizei present, bool highResolutionScene);
};
