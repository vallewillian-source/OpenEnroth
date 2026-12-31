#pragma once

#include <string_view>

#include "Library/Geometry/Size.h"
#include "Library/Image/Image.h"

/**
 * Supplies replacement pixels for world bitmaps.
 *
 * Implementations return an image with the requested size or an empty image to keep the original bitmap.
 */
class BitmapOverride {
 public:
    virtual ~BitmapOverride() = default;

    /**
     * @param name                      Entry name in `bitmaps.lod` in lower case.
     * @param size                      Size of the original bitmap.
     * @return                          Replacement image with the same size or an empty image to keep the original.
     */
    virtual RgbaImage loadBitmap(std::string_view name, Sizei size) = 0;
};
