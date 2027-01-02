#pragma once

#include <string>

#include "Library/Geometry/Rect.h"
#include "Library/Geometry/Size.h"
#include "Library/Image/Image.h"

/**
 * @param rect                          Screen rect to draw the minimap at.
 * @param zoom                          The number of screen pixels a location map should take. Default outdoor zoom
 *                                      level is 512, so that means that an outdoor location map would take 512x512
 *                                      pixels on screen if not cropped. For indoor locations, this is the number of
 *                                      screen pixels an indoor location the size of a regular outdoor location would
 *                                      take. Note that outdoor location size is 2^16x2^16 in in-game coordinates.
 * @offset 0x441D38
 */
void GameUI_DrawMinimap(const Recti &rect, int zoom);

/**
 * Renders the minimap into an image of the given size, for drawing on the fullscreen panels layer.
 *
 * @param size                          Image size in pixels. The image keeps the world coverage of the classic
 *                                      137x117 minimap, scaled to the size.
 * @param zoom                          Minimap zoom, with the same meaning as in GameUI_DrawMinimap.
 * @return                              Rendered minimap image, without the compass strip and the panel frame.
 */
RgbaImage GameUI_RenderMinimapImage(Sizei size, int zoom);

std::string GameUI_GetMinimapHintText();

/**
 * @param viewportRect                  Minimap viewport rectangle in logical click units.
 * @return                              Hint text for the mouse position over the given viewport.
 */
std::string GameUI_GetMinimapHintText(const Recti &viewportRect);
