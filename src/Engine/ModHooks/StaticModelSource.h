#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "Library/Geometry/Vec.h"
#include "Utility/Memory/Blob.h"

/**
 * Vertex of a static model in engine world coordinates.
 */
struct StaticModelVertex {
    Vec3f position;
    Vec3f normal;
    Vec2f texcoord;
};

/**
 * One material of a static model and its PNG images.
 *
 * The images stay encoded until the renderer uploads them, so only one decoded image is in memory at a time.
 */
struct StaticModelMaterial {
    std::string name;
    Blob colorPng;
    Blob normalPng;
    Blob roughnessPng;
};

/**
 * Triangles of a static model that share a material.
 *
 * `vertices` holds a triangle list, three consecutive vertices per triangle.
 */
struct StaticModelBatch {
    int material = 0; // Index into `StaticModel::materials`.
    std::vector<StaticModelVertex> vertices;
};

/**
 * Static model placed on a map.
 *
 * Vertex positions and normals are in model space: glTF axes converted to engine axes (x, -z, y), unscaled and with
 * no heading or position applied. The world transform is scale, then rotation around Z by `heading - 90` degrees,
 * then translation by `position`. Bounds are model space bounds as well.
 *
 * Engine coordinates are Z up, +X east and +Y north.
 */
struct StaticModel {
    std::string path; // Model file path, shared by all instances of the same file.
    std::vector<StaticModelMaterial> materials;
    std::vector<StaticModelBatch> batches;
    Vec3f boundsMin;
    Vec3f boundsMax;
    Vec3f position; // Placement translation in engine world units.
    float heading = 90.0f; // Placement heading in degrees, 0 east and 90 north (90 is no rotation).
    float scale = 100.0f; // Engine units per model unit.
    bool solid = true; // Whether collision uses the triangles of this model.
};

/**
 * Supplies the static models placed on the maps of the game.
 *
 * Implemented by the mods. The engine holds a pointer that is null when no mod provides models.
 */
class StaticModelSource {
 public:
    virtual ~StaticModelSource() = default;

    /**
     * Returns the models placed on a map.
     *
     * Missing or invalid files are reported with a warning and skipped. Callers may request the same map again, e.g.
     * after the renderer dropped its resources.
     *
     * @param mapFileName               Map file name as stored in the map table, e.g. `out01.odm`.
     * @return                          Static models of the map in load order, or an empty list.
     */
    virtual std::vector<StaticModel> modelsForMap(std::string_view mapFileName) = 0;
};
