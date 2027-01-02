#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "Library/Geometry/Vec.h"
#include "Utility/Memory/Blob.h"

/**
 * One splattable ground material of the ground detail map.
 *
 * The material index is the layer inside the engine material arrays. Albedo is sRGB RGB, normal is OpenGL +Y up and
 * roughness is grayscale with 0 smooth and 1 rough.
 */
struct GroundMaterialDef {
    std::string name;
    float tileMeters = 4.0f; // Size of one texture repeat in the world.
    Blob albedoPng;
    Blob normalPng;
    Blob roughnessPng;
};

/**
 * One decal layer of the ground detail map.
 *
 * The PNG holds the mark appearance in RGB and the straight alpha weight in A, 0 meaning pure ground.
 */
struct GroundDecalLayerDef {
    std::string type;
    int layer = 0;
    Blob png;
    float widthMeters = 1.0f;
    float heightMeters = 1.0f;
};

/**
 * Placement of one ground decal in engine world coordinates.
 */
struct GroundDecalPlacement {
    int layer = 0;
    Vec2f position; // Engine world coordinates, Z is sampled from the terrain by the renderer.
    float rotationDeg = 0.0f; // Heading in degrees, 0 east and 90 north. The image top points along the heading.
    float scale = 1.0f;
    float opacity = 1.0f;
};

/**
 * Ground detail data of one outdoor map: splat map, PBR materials and ground decals.
 */
struct GroundDetail {
    std::string map;
    int splatWidth = 0;
    int splatHeight = 0;
    Vec2f origin; // South-west corner of the splat rectangle in engine world units.
    Vec2f size; // Width and height of the splat rectangle in engine world units.
    float cellMeters = 6.4f; // Size of the cells used to break texture repetition.
    Blob splatRgbaPng; // RGBA weights of materials 0..3, row 0 at north.
    Blob gravelPng; // Grayscale weight of the fifth material, row 0 at north.
    std::vector<GroundMaterialDef> materials; // Five materials in layer order.
    std::vector<GroundDecalLayerDef> decals; // Decal layers by layer number.
    std::vector<GroundDecalPlacement> placements;
};

/**
 * Supplies the ground detail of the outdoor maps.
 *
 * Implemented by the mods. The engine holds a pointer that is null when no mod provides ground detail. With a null
 * pointer or no data for the map, the terrain is drawn with the classic per-cell tiles.
 */
class GroundDetailSource {
 public:
    virtual ~GroundDetailSource() = default;

    /**
     * Returns the ground detail of a map.
     *
     * Invalid files are reported with a warning and skipped, and the classic terrain keeps working. Callers may ask
     * for the same map again, e.g. after the renderer dropped its resources.
     *
     * @param mapFileName               Map file name as stored in the map table, e.g. `out01.odm`.
     * @return                          Ground detail of the map, or null when the map has none.
     */
    virtual const GroundDetail *groundDetailForMap(std::string_view mapFileName) = 0;
};
