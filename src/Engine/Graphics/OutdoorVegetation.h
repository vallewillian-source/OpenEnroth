#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "Library/Geometry/Rect.h"
#include "Library/Geometry/Vec.h"

class Blob;
class GraphicsImage;
class OutdoorTerrain;

/**
 * Vegetation of a large outdoor map, read from `data/<map>.veg`.
 *
 * Plants are grouped in regions of 16 x 16 terrain cells, and drawing only visits the regions within range and in
 * view.
 */
class OutdoorVegetation {
 public:
    ~OutdoorVegetation();

    /**
     * Replaces the loaded vegetation with the contents of `data/<map>.veg`. A missing or invalid file leaves the
     * vegetation empty and logs a warning.
     *
     * @param mapFilename               ODM filename of the map, e.g. `out01.odm`.
     * @param terrain                   Terrain used to find the height of each plant.
     */
    void load(std::string_view mapFilename, const OutdoorTerrain &terrain);

    void clear();

    /**
     * Releases the GPU texture of the atlas. It is created again on the next draw.
     */
    void releaseAtlasRenderId();

    /**
     * Draws the visible plants within `graphics.vegetation_distance`, nearest regions first. With the atlas built,
     * the plants are drawn in their own pass before the common billboards. Otherwise they are added to the common
     * billboards of the current frame.
     */
    void draw();

 private:
    struct Species {
        GraphicsImage *sprite = nullptr;
        float scale = 1.0f;
        float width = 0.0f;
        float height = 0.0f;
        int paletteId = 0;
        Rectf textureRect = Rectf(0.0f, 0.0f, 1.0f, 1.0f);
    };

    struct Plant {
        Vec3f pos;
        float scale = 1.0f;
        uint8_t species = 0;
        bool mirrored = false;
    };

    struct Region {
        Vec3f center;
        float radius = 0.0f;
        std::vector<Plant> plants;
    };

    /**
     * @param blob                      File contents.
     * @param terrain                   Terrain used to find the height of each plant.
     * @param filename                  File path shown in warnings.
     * @return                          Whether the file is valid and was loaded.
     */
    bool loadData(const Blob &blob, const OutdoorTerrain &terrain, std::string_view filename);

    /**
     * Packs the loaded species into one texture and stores their rects in it. Leaves the species rects at the full
     * texture and logs a warning if the atlas cannot be built.
     *
     * @param filename                  File path shown in warnings.
     * @return                          Whether the atlas was built.
     */
    bool buildAtlas(std::string_view filename);

    std::vector<Species> _species;
    std::vector<Region> _regions;
    std::vector<size_t> _regionOrder;
    std::unique_ptr<GraphicsImage> _atlas;
    bool _limitReported = false;
};
