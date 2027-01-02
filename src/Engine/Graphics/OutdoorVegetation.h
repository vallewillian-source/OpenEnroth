#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "Engine/Graphics/Renderer/Renderer.h"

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
    struct CanopyVertex {
        Vec3f pos;
        Vec2f texuv;
        Vec3f normal;
    };

    struct CanopyBlock {
        Vec3f center;
        float radius = 0.0f;
        float horizontalRadius = 0.0f;
        size_t firstVertex = 0;
        size_t vertexCount = 0;
    };

    static constexpr float fadeFraction = 0.15f;

    ~OutdoorVegetation();

    /**
     * Replaces the loaded vegetation with the contents of `data/<map>.veg` and `data/<map>.cop`. Missing or invalid
     * files leave the corresponding layer empty and log a warning.
     *
     * @param mapFilename               ODM filename of the map, e.g. `out01.odm`.
     * @param terrain                   Terrain used to find the height of each plant and canopy vertex.
     */
    void load(std::string_view mapFilename, const OutdoorTerrain &terrain);

    void clear();

    /**
     * Releases the GPU texture of the atlas. It is created again on the next draw.
     */
    void releaseAtlasRenderId();

    /**
     * Releases the GPU texture of the canopy shell. It is created again on the next draw.
     */
    void releaseCanopyRenderId();

    /**
     * Releases the GPU buffers of the vegetation regions. They are uploaded again on the next draw.
     */
    void releaseRegionBuffers();

    /**
     * Draws the visible plants within `graphics.vegetation_distance`, nearest regions first. With the atlas built,
     * the visible regions are drawn from their fixed buffers in the vegetation pass before the common billboards.
     * Otherwise the plants are added to the common billboards of the current frame.
     */
    void draw();

    [[nodiscard]] uint64_t canopyRevision() const {
        return _canopyRevision;
    }

    [[nodiscard]] bool hasCanopy() const {
        return _canopyTexture && !_canopyBlocks.empty();
    }

    [[nodiscard]] const std::vector<CanopyVertex> &canopyVertices() const {
        return _canopyVertices;
    }

    [[nodiscard]] const std::vector<CanopyBlock> &canopyBlocks() const {
        return _canopyBlocks;
    }

    [[nodiscard]] GraphicsImage *canopyTexture() const {
        return _canopyTexture.get();
    }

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

    struct SubRegion {
        Vec3f center;
        float radius = 0.0f;
        int plantCount = 0;
    };

    struct Region {
        Vec3f center;
        float radius = 0.0f;
        std::vector<Plant> plants;
        std::vector<SubRegion> subRegions;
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

    /**
     * Loads `data/<stem>.cop` and `data/<stem>-cop.png` next to the vegetation file and builds the canopy mesh and
     * texture. A missing or invalid file leaves the canopy empty and logs a warning.
     *
     * @param terrain                   Terrain used to find the height of each canopy vertex.
     * @param stem                      Map filename without its extension, e.g. `out01`.
     */
    void loadCanopy(const OutdoorTerrain &terrain, std::string_view stem);

    /**
     * Splits every region into bounds of 4 x 4 terrain cells used to count visible plants.
     */
    void buildSubRegions();

    /**
     * Uploads the plants of every region into the renderer. Requires the atlas to be built.
     */
    void buildRegionBuffers();

    /**
     * Computes the bounding sphere of the given plants.
     *
     * @param plants                    Plants to bound.
     * @param[out] center               Center of the bounding sphere.
     * @param[out] radius               Radius of the bounding sphere.
     */
    void computeBounds(const std::vector<Plant> &plants, Vec3f *center, float *radius) const;

    std::vector<Species> _species;
    std::vector<Region> _regions;
    std::vector<size_t> _regionOrder;
    std::vector<VegetationRegionDraw> _drawList;
    std::unique_ptr<GraphicsImage> _atlas;
    std::unique_ptr<GraphicsImage> _canopyTexture;
    std::vector<CanopyVertex> _canopyVertices;
    std::vector<CanopyBlock> _canopyBlocks;
    uint64_t _canopyRevision = 0;
    bool _regionBuffersDirty = false;
    bool _limitReported = false;
};
