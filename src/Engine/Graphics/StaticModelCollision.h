#pragma once

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <vector>

#include "Library/Geometry/BBox.h"
#include "Library/Geometry/Vec.h"

class StaticModelSource;
struct StaticModel;

constexpr float staticModelWalkableNormalZ = 0.9f; // Surfaces flatter than about 26 degrees count as walkable floors.
constexpr float staticModelStepHeight = 60.0f; // Highest step onto a static model floor the party can climb.

/**
 * One triangle of a static model in engine world coordinates.
 */
struct StaticModelCollisionTriangle {
    Vec3f v0;
    Vec3f v1;
    Vec3f v2;
    Vec3f normal; // Unit normal from the vertex winding.
    float maxZ = 0.0f; // Highest z of the three vertices.
};

/**
 * Spatial index of the static model triangles of an outdoor map.
 *
 * Triangles are bucketed in a uniform 3D grid. The index keeps only vertex positions, so parsed models and their
 * texture blobs are released once it is built.
 */
class StaticModelCollision {
 public:
    /**
     * Replaces the collision geometry with the models of the given map.
     *
     * @param source                    Static model hook, or null when mods are off.
     * @param mapFileName               Map file name as stored in the map table, e.g. `out01.odm`.
     */
    void load(StaticModelSource *source, std::string_view mapFileName);

    void clear();

    /**
     * @return                          Whether the index holds no triangle.
     */
    [[nodiscard]] bool empty() const;

    /**
     * Calls `fn` for every triangle whose grid cells overlap the box. A triangle spanning several cells can be visited
     * more than once.
     *
     * @param box                       World space box to query.
     * @param fn                        Callable taking `const StaticModelCollisionTriangle &`.
     */
    template<class Fn>
    void forEachTriangle(const BBoxf &box, Fn &&fn) const {
        if (_triangles.empty())
            return;

        int x0 = cellCoord(box.x1);
        int x1 = cellCoord(box.x2);
        int y0 = cellCoord(box.y1);
        int y1 = cellCoord(box.y2);
        int z0 = cellCoord(box.z1);
        int z1 = cellCoord(box.z2);
        for (int z = z0; z <= z1; z++) {
            for (int y = y0; y <= y1; y++) {
                for (int x = x0; x <= x1; x++) {
                    uint64_t key = packCell(x, y, z);
                    auto it = std::lower_bound(_cells.begin(), _cells.end(), key, [](const Cell &cell, uint64_t value) {
                        return cell.key < value;
                    });
                    if (it == _cells.end() || it->key != key)
                        continue;
                    for (uint32_t i = 0; i < it->count; i++)
                        fn(_triangles[_cellTriangles[it->first + i]]);
                }
            }
        }
    }

    /**
     * Finds the highest walkable surface covering a position.
     *
     * @param pos                       World position, only its x and y are used.
     * @param minHeight                 Lowest height to consider.
     * @param maxHeight                 Highest height to consider.
     * @param[out] outHeight            Height of the highest walkable surface.
     * @return                          Whether a walkable surface was found.
     */
    bool floorHeight(const Vec3f &pos, float minHeight, float maxHeight, float *outHeight) const;

 private:
    struct Cell {
        uint64_t key = 0;
        uint32_t first = 0; // Index into `_cellTriangles`.
        uint32_t count = 0;
    };

    static int cellCoord(float value);
    static uint64_t packCell(int x, int y, int z);

    void build(const std::vector<StaticModel> &models);

 private:
    std::vector<StaticModelCollisionTriangle> _triangles;
    std::vector<Cell> _cells;
    std::vector<uint32_t> _cellTriangles;
};
