#pragma once

#include "Library/Color/Color.h"
#include "Library/Geometry/Rect.h"
#include "Library/Image/Image.h"

#include "HudSkin.h"

/**
 * Destination for HUD panel drawing, in panels layer pixels.
 *
 * The renderer panels layer provides the implementation. `image` is owned by `HudSkin` and keeps the same address for
 * the lifetime of the skin, so an implementation can cache GPU uploads by image address.
 */
class HudDrawTarget {
 public:
    virtual ~HudDrawTarget() = default;

    /**
     * Draws a part of a frame image into a rectangle of the panels layer.
     *
     * @param image                     Decoded frame owned by HudSkin.
     * @param srcRect                   Source rectangle in image pixels.
     * @param dstRect                   Destination rectangle in panels layer pixels.
     * @param tint                      Multiplicative color mask, white for no tint.
     */
    virtual void drawImage(const RgbaImage &image, const Recti &srcRect, const Recti &dstRect, Color tint) = 0;

    /**
     * Fills a rectangle of the panels layer with a solid color.
     *
     * @param rect                      Rectangle in panels layer pixels.
     * @param color                     Fill color, alpha included.
     */
    virtual void fillRect(const Recti &rect, Color color) = 0;
};

/**
 * Draws HUD panel frames and their fallback shapes.
 *
 * The painter works in panels layer pixels. A piece missing from `HudSkin` is replaced by a plain shape in the art
 * direction palette, without stopping the game.
 */
class HudPainter {
 public:
    /**
     * @param skin                      Decoded frames shared by the panels.
     * @param target                    Panels layer that receives the draw calls.
     */
    HudPainter(HudSkin &skin, HudDrawTarget &target);
    virtual ~HudPainter() = default;

    /**
     * Draws a fixed piece scaled into `dstRect`.
     *
     * @param piece                     Frame to draw.
     * @param dstRect                   Destination rectangle in panels layer pixels.
     * @param tint                      Multiplicative color mask, white for no tint.
     */
    void drawFixed(HudPiece piece, const Recti &dstRect, Color tint = Color(255, 255, 255));

    /**
     * Draws a nine-slice piece into `dstRect`, keeping the 40 px corners at their scaled size.
     *
     * @param piece                     Frame to draw, such as `ui_bib_painel.png`.
     * @param dstRect                   Destination rectangle in panels layer pixels, at least 80 px on a side.
     * @param scale                     Art scale from HudLayout, so the corners scale with the panels.
     * @param tint                      Multiplicative color mask, white for no tint.
     */
    void drawNineSlice(HudPiece piece, const Recti &dstRect, float scale, Color tint = Color(255, 255, 255));

    /**
     * Draws the filled part of a bar, clipped from the bottom up.
     *
     * @param piece                     Bar frame, such as `ui_status_barra_vida_verde.png`.
     * @param dstRect                   Full bar rectangle in panels layer pixels.
     * @param fraction                  Filled fraction, clamped from 0 to 1.
     * @param tint                      Multiplicative color mask, white for no tint.
     */
    void drawClippedBar(HudPiece piece, const Recti &dstRect, float fraction, Color tint = Color(255, 255, 255));

 private:
    void drawFallback(HudPiece piece, const Recti &dstRect) const;
    void drawBorder(const Recti &dstRect, Color color) const;

 private:
    HudSkin &_skin;
    HudDrawTarget &_target;
};
