#pragma once

#include <array>
#include <span>

#include "Library/Geometry/Point.h"
#include "Library/Image/Image.h"

#include "Engine/Data/TileEnums.h"

struct TileData;
struct OutdoorLocation_MM7;

/**
 * Grid cell index that sits on the world origin. Shipped maps use 64, large maps use half of their grid.
 */
extern int outdoorGridCenter;

/**
 * A note on grid coordinates. In grid coordinates Y-axis points south (down on the minimap), X-axis points east (right
 * on the minimap), `(0, 0)` is NW (top-left) corner of the map.
 *
 * @param gridPos                       Grid coordinates.
 * @return                              World coordinates of the grid cell's NW (top-left on the minimap) corner.
 * @offset 0x0047F469, 0x0047F476
 */
inline Vec2i gridToWorld(Pointi gridPos) {
    return {(gridPos.x - outdoorGridCenter) << 9, (outdoorGridCenter - gridPos.y) << 9};
}

/**
 * A note on world coordinates. Y-axis points north (up on the minimap), X-axis points east (right on the minimap),
 * `(0, 0)` is in the center of the map.
 *
 * @param worldPos                      Position in world coordinates.
 * @return                              Grid cell coordinates that `worldPos` is in.
 * @offset 0x0047F44B, 0x0047F458
 */
inline Pointi worldToGrid(const Vec3f &worldPos) {
    int worldX = static_cast<int>(std::floor(worldPos.x)); // Truncate towards negative infinity.
    int worldY = static_cast<int>(std::floor(worldPos.y));

    // sar is in original exe, resulting -880 / 512 = -1 and -880 sar 9 = -2.
    int gridX = (worldX >> 9) + outdoorGridCenter;
    int gridY = outdoorGridCenter - 1 - (worldY >> 9);
    return Pointi(gridX, gridY);
}

/**
 * Terrain for outdoor location.
 *
 * Contains geometry & tile data, and provides some convenience methods for accessing it.
 *
 * All methods do bounds checking, so this class effectively presents a view into a location that's infinite in size.
 * Methods ending with `-Unsafe` don't do bounds checking.
 */
class OutdoorTerrain {
 public:
    OutdoorTerrain();

    void createDebugTerrain();

    void changeSeason(int month);

    /**
     * @param cells                     Number of terrain cells per side.
     */
    void reset(int cells);

    /**
     * Loads terrain whose tile ids were baked by the map generator, skipping season and transition recalculation.
     *
     * @param cells                     Number of terrain cells per side.
     * @param heightMap                 (cells + 1) * (cells + 1) height values in world units, 1 unit is 1 cm.
     * @param tileMap                   cells * cells tile ids into the tile table.
     */
    void loadLarge(int cells, std::span<const uint16_t> heightMap, std::span<const uint16_t> tileMap);

    /**
     * @return                          Number of terrain cells per side.
     */
    [[nodiscard]] int cellCount() const {
        return _cells;
    }

    /**
     * @return                          Whether this is a large map, which keeps its own baked tiles and unlocks flight.
     */
    [[nodiscard]] bool isLargeMap() const {
        return _cells > 127;
    }

    /**
     * @return                          Highest terrain height in world units, 1 unit is 1 cm.
     */
    [[nodiscard]] int maxHeight() const {
        return _maxHeight;
    }

    /**
     * @return                          World half extent of the square covered by the location minimap image.
     */
    [[nodiscard]] int mapHalfExtent() const {
        return outdoorGridCenter * 512;
    }

    /**
     * @param worldPos                  World coordinates, only xy component is used.
     * @param imageSize                 Size of the location minimap image.
     * @return                          Position in minimap image pixels with (0, 0) at the top-left corner.
     */
    [[nodiscard]] Vec2f mapImagePosByWorldPos(const Vec3f &worldPos, Sizei imageSize) const {
        double halfExtent = mapHalfExtent();
        return Vec2f(
            static_cast<float>((worldPos.x + halfExtent) / (2.0 * halfExtent) * imageSize.w),
            static_cast<float>((halfExtent - worldPos.y) / (2.0 * halfExtent) * imageSize.h));
    }

    /**
     * @param gridPos                   Grid coordinates.
     * @return                          Terrain height at `gridPos`.
     * @offset 0x00488F2E, 0x0047EE16
     */
    [[nodiscard]] float heightByGrid(Pointi gridPos) const;

    /**
     * @param pos                       World coordinates, only xy component is used by this function.
     * @return                          Terrain height at given position.
     * @offset 0x0048257A
     */
    [[nodiscard]] float heightByPos(const Vec3f &pos) const;

    [[nodiscard]] Vec3i vertexByGridUnsafe(Pointi gridPos) const {
        Vec2i tmp = gridToWorld(gridPos);
        return Vec3i(tmp.x, tmp.y, _heightMap[gridPos]);
    }

    /**
     * @param gridPos                   Grid coordinates.
     * @return                          Tile id at `gridPos` that can then be used to get tile data from `TileTable`.
     */
    [[nodiscard]] int tileIdByGrid(Pointi gridPos) const;

    /**
     * @param gridPos                   Grid coordinates.
     * @return                          Tile data from the global tile table for the tile at `gridPos`.
     * @offset 0x47ED08
     */
    [[nodiscard]] const TileData &tileDataByGrid(Pointi gridPos) const;

    /**
     * @param gridPos                   Grid coordinates.
     * @return                          Tile set for the tile at `gridPos`, or `Tileset_NULL` if the tile is invalid.
     */
    [[nodiscard]] Tileset tilesetByGrid(Pointi gridPos) const;

    [[nodiscard]] Tileset tilesetByPos(const Vec3f &pos) const;

    /**
     * @param gridPos                   Grid coordinates.
     * @return                          Whether the tile at `gridPos` is a water tile. Note that shore tiles are
     *                                  different from water tiles.
     */
    [[nodiscard]] bool isWaterByGrid(Pointi gridPos) const;

    [[nodiscard]] bool isWaterByPos(const Vec3f &pos) const;

    [[nodiscard]] bool isWaterOrShoreByGrid(Pointi gridPos) const;

    /**
     * @param pos                       World coordinates, only xy component is used by this function.
     * @return                          Terrain normal at given position. Terrain normals always point up (`z > 0`).
     * @offset 0x0046DCC8
     */
    [[nodiscard]] Vec3f normalByPos(const Vec3f &pos) const;

    [[nodiscard]] const std::array<Vec3f, 2> &normalsByGridUnsafe(Pointi gridPos) const {
        return _normalMap[gridPos];
    }

    /**
     * @param pos                       World coordinates, only xy component is used by this function.
     * @return                          Whether terrain slope at given position is too high to be climbed or stood on.
     * @offset 0x004823F4
     */
    [[nodiscard]] bool isSlopeTooHighByPos(const Vec3f &pos) const;

    friend void reconstruct(const OutdoorLocation_MM7 &src, OutdoorTerrain *dst); // In CompositeSnapshots.cpp.

 private:
    struct TileGeometry {
        Vec2i v0;
        Vec2i v1; // We have a retarded coordinate system, so v1.y < v0.y, always.
        int z00 = 0;
        int z01 = 0;
        int z10 = 0;
        int z11 = 0;
    };

    void recalculateNormals();
    void recalculateTransitions(Image<int16_t> *tileMap);
    void recalculateMaxHeight();
    [[nodiscard]] TileGeometry tileGeometryByGrid(Pointi gridPos) const;

 private:
    int _cells = 127; // Terrain cells per side, the height map has one more vertex per side.
    std::array<Tileset, 4> _tilesets; // Tileset ids used in this location, [3] is road tileset.
    Image<uint16_t> _heightMap; // Height map in world units, 1 unit is 1 cm.
    int _maxHeight = 0; // Highest value in _heightMap.
    Image<int16_t> _tileMap; // Tile id map, indices into the global tile table.
    Image<int16_t> _originalTileMap; // Same as above, but w/o seasonal changes.
    Image<std::array<Vec3f, 2>> _normalMap; // Terrain normal map, two normals per tile for two triangles.
};
