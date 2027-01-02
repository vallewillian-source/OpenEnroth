#include "OutdoorVegetation.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstring>
#include <exception>
#include <limits>
#include <numeric>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "Engine/Engine.h"
#include "Engine/Data/DecorationData.h"
#include "Engine/Graphics/Camera.h"
#include "Engine/Graphics/Image.h"
#include "Engine/Graphics/OutdoorTerrain.h"
#include "Engine/Graphics/Renderer/Renderer.h"
#include "Engine/Graphics/Sprites.h"
#include "Engine/Graphics/Vis.h"
#include "Engine/Resources/EngineFileSystem.h"
#include "Engine/Tables/DecorationTable.h"

#include "Library/Image/Image.h"
#include "Library/Image/Png.h"
#include "Library/Logger/Logger.h"

#include "Utility/Memory/Blob.h"

static constexpr std::string_view vegetationMarker = "OE1567-VEG-1";
static constexpr size_t markerSize = 16;
static constexpr size_t headerSize = 24;
static constexpr size_t speciesRecordSize = 16;
static constexpr size_t plantRecordSize = 12;
static constexpr uint8_t plantFlagMirrored = 0x1;
static constexpr double regionSize = 16 * 512.0; // 16 x 16 terrain cells.
static constexpr double subRegionSize = regionSize / 4; // 4 x 4 terrain cells inside a region.
static constexpr float baseSink = 16.0f; // Sinks the base so plants do not float on slopes.
static constexpr int maxVegetationBillboards = 4600; // Without the atlas, plants share the MAX_BILLBOARDS_D3D billboards.
static constexpr int maxAtlasVegetationBillboards = 14000;
static constexpr int atlasMinWidth = 1024;
static constexpr int atlasPadding = 4;
static constexpr int atlasMaxSize = 4096;

static constexpr std::string_view canopyMarker = "OE1567-COP-1";
static constexpr size_t canopyHeaderSize = 36;
static constexpr uint64_t canopyMaxGridPoints = 4'000'000;
static constexpr int canopyMaxTextureSize = 8192;
static constexpr int canopyBlockQuads = 8; // 8 grid steps, about 32 terrain cells.

template <class T>
static T readAt(const Blob &blob, size_t offset) {
    assert(offset + sizeof(T) <= blob.size());
    T result;
    std::memcpy(&result, static_cast<const char *>(blob.data()) + offset, sizeof(T));
    return result;
}

static bool readPaddedName(const char *field, size_t fieldSize, std::string_view *name) {
    size_t length = 0;
    while (length < fieldSize && field[length] != '\0')
        length++;
    if (length == 0 || length == fieldSize)
        return false;
    for (size_t i = length; i < fieldSize; i++)
        if (field[i] != '\0')
            return false;
    *name = std::string_view(field, length);
    return true;
}

static int regionIndex(int32_t coordinate) {
    return static_cast<int>(std::floor(static_cast<double>(coordinate) / regionSize));
}

static float horizontalDistanceSquared(const Vec3f &a, const Vec3f &b) {
    return Vec2f(a.x - b.x, a.y - b.y).lengthSqr();
}

static float horizontalDistance(const Vec3f &a, const Vec3f &b) {
    return std::sqrt(horizontalDistanceSquared(a, b));
}

OutdoorVegetation::~OutdoorVegetation() = default;

void OutdoorVegetation::load(std::string_view mapFilename, const OutdoorTerrain &terrain) {
    clear();

    std::string_view stem = mapFilename;
    if (size_t dot = stem.rfind('.'); dot != std::string_view::npos)
        stem = stem.substr(0, dot);
    std::string vegFilename = fmt::format("data/{}.veg", stem);

    if (!dfs->exists(vegFilename)) {
        MM_WARNING("Vegetation file '{}' is missing, the map will have no vegetation", vegFilename);
        return;
    }

    Blob blob;
    try {
        blob = dfs->read(vegFilename);
    } catch (const std::exception &e) {
        MM_WARNING("Failed to read vegetation '{}': {}", vegFilename, e.what());
        return;
    }

    if (loadData(blob, terrain, vegFilename))
        loadCanopy(terrain, stem);
}

void OutdoorVegetation::clear() {
    _species.clear();
    _regions.clear();
    _regionOrder.clear();
    _drawList.clear();
    _atlas.reset();
    _canopyTexture.reset();
    _canopyVertices.clear();
    _canopyBlocks.clear();
    _canopyRevision++;
    _regionBuffersDirty = false;
    _limitReported = false;
    if (render)
        render->ClearVegetationRegions();
}

void OutdoorVegetation::releaseAtlasRenderId() {
    if (_atlas)
        _atlas->releaseRenderId();
}

void OutdoorVegetation::releaseCanopyRenderId() {
    if (_canopyTexture)
        _canopyTexture->releaseRenderId();
}

void OutdoorVegetation::releaseRegionBuffers() {
    if (render)
        render->ClearVegetationRegions();
    _drawList.clear();
    _regionBuffersDirty = _atlas != nullptr && !_regions.empty();
}

bool OutdoorVegetation::loadData(const Blob &blob, const OutdoorTerrain &terrain, std::string_view filename) {
    auto fail = [&](std::string_view reason) {
        MM_WARNING("Ignoring vegetation '{}': {}", filename, reason);
        clear();
        return false;
    };

    if (blob.size() < headerSize)
        return fail("file is shorter than the header");

    const char *data = static_cast<const char *>(blob.data());
    std::array<char, markerSize> expectedMarker{};
    std::memcpy(expectedMarker.data(), vegetationMarker.data(), vegetationMarker.size());
    if (std::memcmp(data, expectedMarker.data(), markerSize) != 0)
        return fail("bad marker");

    uint32_t speciesCount = readAt<uint32_t>(blob, 16);
    uint32_t plantCount = readAt<uint32_t>(blob, 20);
    uint64_t expectedSize = headerSize + static_cast<uint64_t>(speciesCount) * speciesRecordSize +
                            static_cast<uint64_t>(plantCount) * plantRecordSize;
    if (expectedSize != blob.size())
        return fail(fmt::format("expected {} bytes, got {}", expectedSize, blob.size()));

    if (!pDecorationTable || !pSpriteFrameTable)
        return fail("decoration or sprite tables are not loaded");

    size_t offset = headerSize;
    _species.reserve(speciesCount);
    for (uint32_t i = 0; i < speciesCount; i++, offset += speciesRecordSize) {
        std::string_view name;
        if (!readPaddedName(data + offset, speciesRecordSize, &name))
            return fail(fmt::format("species {} has a malformed name", i));

        DecorationId decorationId = pDecorationTable->decorationId(name);
        if (decorationId == DECORATION_NULL)
            return fail(fmt::format("species '{}' is not a decoration", name));

        const DecorationData *decoration = pDecorationTable->decoration(decorationId);
        int spriteId = decoration->uSpriteID;
        if (spriteId <= 0 || static_cast<size_t>(spriteId) >= pSpriteFrameTable->pSpriteSFrames.size())
            return fail(fmt::format("species '{}' has an invalid sprite id", name));

        pSpriteFrameTable->InitializeSprite(spriteId);
        SpriteFrame *frame = pSpriteFrameTable->GetFrame(spriteId, Duration::fromTicks(0));
        if (!frame || !frame->sprites[0])
            return fail(fmt::format("sprite of species '{}' is missing", name));

        Species species;
        species.sprite = frame->sprites[0].get();
        species.scale = frame->scale;
        species.paletteId = frame->paletteId;
        species.width = static_cast<float>(species.sprite->width());
        species.height = static_cast<float>(species.sprite->height());
        if (species.width <= 0.0f || species.height <= 0.0f)
            return fail(fmt::format("sprite of species '{}' is empty", name));
        _species.push_back(species);
    }

    struct PendingPlant {
        int regionX = 0;
        int regionY = 0;
        Plant plant;
    };

    std::vector<PendingPlant> pending;
    pending.reserve(plantCount);
    for (uint32_t i = 0; i < plantCount; i++, offset += plantRecordSize) {
        int32_t x = readAt<int32_t>(blob, offset);
        int32_t y = readAt<int32_t>(blob, offset + 4);
        uint16_t scaleThousandths = readAt<uint16_t>(blob, offset + 8);
        uint8_t speciesIndex = readAt<uint8_t>(blob, offset + 10);
        uint8_t flags = readAt<uint8_t>(blob, offset + 11);

        if (speciesIndex >= _species.size())
            return fail(fmt::format("plant {} has an invalid species index {}", i, speciesIndex));

        Plant plant;
        plant.pos = Vec3f(static_cast<float>(x), static_cast<float>(y),
                          terrain.heightByPos(Vec3f(static_cast<float>(x), static_cast<float>(y), 0.0f)) - baseSink);
        plant.scale = _species[speciesIndex].scale * (scaleThousandths / 1000.0f);
        plant.species = speciesIndex;
        plant.mirrored = (flags & plantFlagMirrored) != 0;

        pending.push_back({regionIndex(x), regionIndex(y), plant});
    }

    std::sort(pending.begin(), pending.end(), [](const PendingPlant &left, const PendingPlant &right) {
        return std::tie(left.regionX, left.regionY) < std::tie(right.regionX, right.regionY);
    });

    for (size_t begin = 0; begin < pending.size();) {
        size_t end = begin + 1;
        while (end < pending.size() && pending[end].regionX == pending[begin].regionX &&
               pending[end].regionY == pending[begin].regionY)
            end++;

        Region region;
        region.plants.reserve(end - begin);
        for (size_t i = begin; i < end; i++)
            region.plants.push_back(pending[i].plant);
        computeBounds(region.plants, &region.center, &region.radius);
        _regions.push_back(std::move(region));
        begin = end;
    }

    if (!_species.empty() && engine->config->graphics.VegetationAtlas.value()) {
        if (buildAtlas(filename)) {
            buildSubRegions();
            buildRegionBuffers();
        }
    }

    return true;
}

bool OutdoorVegetation::buildAtlas(std::string_view filename) {
    auto fail = [&](std::string_view reason) {
        MM_WARNING("Vegetation atlas for '{}' is disabled because {}, drawing each species separately", filename, reason);
        return false;
    };

    for (const Species &species : _species) {
        if (species.paletteId == 0)
            return fail("a species uses palette 0");
    }

    struct AtlasImage {
        size_t species = 0;
        const RgbaImage *image = nullptr;
        int x = 0;
        int y = 0;
    };

    std::vector<AtlasImage> images;
    images.reserve(_species.size());
    for (size_t i = 0; i < _species.size(); i++)
        images.push_back({i, &_species[i].sprite->rgba(), 0, 0});

    std::stable_sort(images.begin(), images.end(), [](const AtlasImage &left, const AtlasImage &right) {
        return left.image->height() > right.image->height();
    });

    int maxWidth = 0;
    for (const AtlasImage &entry : images)
        maxWidth = std::max(maxWidth, entry.image->width());
    int atlasWidth = std::max(atlasMinWidth, maxWidth + 2 * atlasPadding);
    if (atlasWidth > atlasMaxSize)
        return fail(fmt::format("its width of {} pixels is above {}", atlasWidth, atlasMaxSize));

    int cursorX = atlasPadding;
    int cursorY = atlasPadding;
    int rowHeight = 0;
    for (AtlasImage &entry : images) {
        int width = entry.image->width();
        int height = entry.image->height();
        if (cursorX + width + atlasPadding > atlasWidth) {
            cursorY += rowHeight + atlasPadding;
            cursorX = atlasPadding;
            rowHeight = 0;
        }
        entry.x = cursorX;
        entry.y = cursorY;
        cursorX += width + atlasPadding;
        rowHeight = std::max(rowHeight, height);
    }
    int atlasHeight = cursorY + rowHeight + atlasPadding;
    if (atlasHeight > atlasMaxSize)
        return fail(fmt::format("its height of {} pixels is above {}", atlasHeight, atlasMaxSize));

    RgbaImage pixels = RgbaImage::solid(Color(0, 0, 0, 0), atlasWidth, atlasHeight);
    for (const AtlasImage &entry : images) {
        const RgbaImage &image = *entry.image;
        for (int y = 0; y < image.height(); y++)
            std::copy(image[y].begin(), image[y].end(), pixels[entry.y + y].begin() + entry.x);
    }

    try {
        _atlas = GraphicsImage::Create(std::move(pixels));
    } catch (const std::exception &e) {
        return fail(e.what());
    }

    for (const AtlasImage &entry : images) {
        _species[entry.species].textureRect = Rectf(static_cast<float>(entry.x) / atlasWidth,
                                                    static_cast<float>(entry.y) / atlasHeight,
                                                    static_cast<float>(entry.image->width()) / atlasWidth,
                                                    static_cast<float>(entry.image->height()) / atlasHeight);
    }

    return true;
}

void OutdoorVegetation::loadCanopy(const OutdoorTerrain &terrain, std::string_view stem) {
    std::string copFilename = fmt::format("data/{}.cop", stem);
    std::string pngFilename = fmt::format("data/{}-cop.png", stem);

    auto fail = [&](std::string_view reason) {
        MM_WARNING("Ignoring canopy '{}': {}", copFilename, reason);
    };

    if (!dfs->exists(copFilename)) {
        fail("file is missing");
        return;
    }

    Blob copBlob;
    try {
        copBlob = dfs->read(copFilename);
    } catch (const std::exception &e) {
        fail(fmt::format("failed to read it ({})", e.what()));
        return;
    }

    if (copBlob.size() < canopyHeaderSize) {
        fail("file is shorter than the header");
        return;
    }

    const char *copData = static_cast<const char *>(copBlob.data());
    std::array<char, markerSize> expectedMarker{};
    std::memcpy(expectedMarker.data(), canopyMarker.data(), canopyMarker.size());
    if (std::memcmp(copData, expectedMarker.data(), markerSize) != 0) {
        fail("bad marker");
        return;
    }

    uint32_t cols = readAt<uint32_t>(copBlob, 16);
    uint32_t rows = readAt<uint32_t>(copBlob, 20);
    float step = readAt<float>(copBlob, 24);
    float originX = readAt<float>(copBlob, 28);
    float originY = readAt<float>(copBlob, 32);
    uint64_t pointCount = static_cast<uint64_t>(cols) * rows;
    if (cols < 2 || rows < 2 || pointCount > canopyMaxGridPoints) {
        fail(fmt::format("invalid grid size {} x {}", cols, rows));
        return;
    }
    if (!std::isfinite(step) || step <= 0.0f || !std::isfinite(originX) || !std::isfinite(originY)) {
        fail("invalid grid geometry");
        return;
    }
    uint64_t expectedSize = canopyHeaderSize + pointCount * sizeof(uint16_t);
    if (expectedSize != copBlob.size()) {
        fail(fmt::format("expected {} bytes, got {}", expectedSize, copBlob.size()));
        return;
    }

    RgbaImage image;
    try {
        Blob pngBlob = dfs->read(pngFilename);
        image = png::decode(pngBlob);
    } catch (const std::exception &e) {
        MM_WARNING("Ignoring canopy '{}': failed to read texture '{}' ({})", copFilename, pngFilename, e.what());
        return;
    }
    if (image.width() < 1 || image.height() < 1 || image.width() > canopyMaxTextureSize ||
        image.height() > canopyMaxTextureSize) {
        fail(fmt::format("texture '{}' has unsupported size {} x {}", pngFilename, image.width(), image.height()));
        return;
    }

    std::vector<uint16_t> heights(pointCount);
    std::memcpy(heights.data(), copData + canopyHeaderSize, pointCount * sizeof(uint16_t));

    std::vector<float> gridZ(pointCount);
    for (uint32_t row = 0; row < rows; row++) {
        float y = originY + static_cast<float>(row) * step;
        for (uint32_t col = 0; col < cols; col++) {
            float x = originX + static_cast<float>(col) * step;
            size_t index = static_cast<size_t>(row) * cols + col;
            gridZ[index] = terrain.heightByPos(Vec3f(x, y, 0.0f)) + static_cast<float>(heights[index]);
        }
    }

    std::vector<CanopyVertex> gridVertices(pointCount);
    for (uint32_t row = 0; row < rows; row++) {
        uint32_t rowBefore = row > 0 ? row - 1 : row;
        uint32_t rowAfter = row + 1 < rows ? row + 1 : row;
        for (uint32_t col = 0; col < cols; col++) {
            uint32_t colBefore = col > 0 ? col - 1 : col;
            uint32_t colAfter = col + 1 < cols ? col + 1 : col;
            size_t index = static_cast<size_t>(row) * cols + col;
            float dzdx = (gridZ[static_cast<size_t>(row) * cols + colAfter] -
                          gridZ[static_cast<size_t>(row) * cols + colBefore]) /
                         (static_cast<float>(colAfter - colBefore) * step);
            float dzdy = (gridZ[static_cast<size_t>(rowAfter) * cols + col] -
                          gridZ[static_cast<size_t>(rowBefore) * cols + col]) /
                         (static_cast<float>(rowAfter - rowBefore) * step);
            float length = std::sqrt(dzdx * dzdx + dzdy * dzdy + 1.0f);

            CanopyVertex &vertex = gridVertices[index];
            vertex.pos = Vec3f(originX + static_cast<float>(col) * step,
                               originY + static_cast<float>(row) * step, gridZ[index]);
            vertex.texuv = Vec2f(static_cast<float>(col) / static_cast<float>(cols - 1),
                                 1.0f - static_cast<float>(row) / static_cast<float>(rows - 1));
            vertex.normal = Vec3f(-dzdx / length, -dzdy / length, 1.0f / length);
        }
    }

    std::vector<CanopyVertex> vertices;
    vertices.reserve(static_cast<size_t>(cols - 1) * (rows - 1) * 6);
    std::vector<CanopyBlock> blocks;
    for (uint32_t row0 = 0; row0 + 1 < rows; row0 += canopyBlockQuads) {
        uint32_t row1 = std::min<uint32_t>(row0 + canopyBlockQuads, rows - 1);
        for (uint32_t col0 = 0; col0 + 1 < cols; col0 += canopyBlockQuads) {
            uint32_t col1 = std::min<uint32_t>(col0 + canopyBlockQuads, cols - 1);
            bool anyCanopy = false;
            for (uint32_t row = row0; row <= row1 && !anyCanopy; row++) {
                for (uint32_t col = col0; col <= col1; col++) {
                    if (heights[static_cast<size_t>(row) * cols + col] != 0) {
                        anyCanopy = true;
                        break;
                    }
                }
            }
            if (!anyCanopy)
                continue;

            CanopyBlock block;
            block.firstVertex = vertices.size();
            for (uint32_t row = row0; row < row1; row++) {
                for (uint32_t col = col0; col < col1; col++) {
                    const CanopyVertex &v00 = gridVertices[static_cast<size_t>(row) * cols + col];
                    const CanopyVertex &v10 = gridVertices[static_cast<size_t>(row) * cols + col + 1];
                    const CanopyVertex &v01 = gridVertices[static_cast<size_t>(row + 1) * cols + col];
                    const CanopyVertex &v11 = gridVertices[static_cast<size_t>(row + 1) * cols + col + 1];
                    vertices.push_back(v00);
                    vertices.push_back(v10);
                    vertices.push_back(v11);
                    vertices.push_back(v00);
                    vertices.push_back(v11);
                    vertices.push_back(v01);
                }
            }
            block.vertexCount = vertices.size() - block.firstVertex;

            Vec3f minPos = vertices[block.firstVertex].pos;
            Vec3f maxPos = minPos;
            for (size_t i = block.firstVertex; i < vertices.size(); i++) {
                minPos.x = std::min(minPos.x, vertices[i].pos.x);
                minPos.y = std::min(minPos.y, vertices[i].pos.y);
                minPos.z = std::min(minPos.z, vertices[i].pos.z);
                maxPos.x = std::max(maxPos.x, vertices[i].pos.x);
                maxPos.y = std::max(maxPos.y, vertices[i].pos.y);
                maxPos.z = std::max(maxPos.z, vertices[i].pos.z);
            }
            block.center = Vec3f((minPos.x + maxPos.x) * 0.5f, (minPos.y + maxPos.y) * 0.5f,
                                 (minPos.z + maxPos.z) * 0.5f);
            float radiusSquared = 0.0f;
            float horizontalRadiusSquared = 0.0f;
            for (size_t i = block.firstVertex; i < vertices.size(); i++) {
                float dx = vertices[i].pos.x - block.center.x;
                float dy = vertices[i].pos.y - block.center.y;
                float dz = vertices[i].pos.z - block.center.z;
                radiusSquared = std::max(radiusSquared, dx * dx + dy * dy + dz * dz);
                horizontalRadiusSquared = std::max(horizontalRadiusSquared, dx * dx + dy * dy);
            }
            block.radius = std::sqrt(radiusSquared);
            block.horizontalRadius = std::sqrt(horizontalRadiusSquared);
            blocks.push_back(block);
        }
    }

    std::unique_ptr<GraphicsImage> texture;
    try {
        texture = GraphicsImage::Create(std::move(image), true);
    } catch (const std::exception &e) {
        MM_WARNING("Ignoring canopy '{}': failed to create texture '{}' ({})", copFilename, pngFilename, e.what());
        return;
    }

    _canopyTexture = std::move(texture);
    _canopyVertices = std::move(vertices);
    _canopyBlocks = std::move(blocks);
    _canopyRevision++;
}

void OutdoorVegetation::buildSubRegions() {
    for (Region &region : _regions) {
        int regionX = static_cast<int>(std::floor(region.plants[0].pos.x / regionSize));
        int regionY = static_cast<int>(std::floor(region.plants[0].pos.y / regionSize));
        std::array<std::vector<Plant>, 16> cellPlants;
        for (const Plant &plant : region.plants) {
            int cellX = static_cast<int>(std::floor(plant.pos.x / subRegionSize)) - regionX * 4;
            int cellY = static_cast<int>(std::floor(plant.pos.y / subRegionSize)) - regionY * 4;
            assert(cellX >= 0 && cellX < 4 && cellY >= 0 && cellY < 4);
            cellPlants[cellY * 4 + cellX].push_back(plant);
        }
        for (const std::vector<Plant> &plants : cellPlants) {
            if (plants.empty())
                continue;
            SubRegion subRegion;
            computeBounds(plants, &subRegion.center, &subRegion.radius);
            subRegion.plantCount = static_cast<int>(plants.size());
            region.subRegions.push_back(subRegion);
        }
    }
}

void OutdoorVegetation::buildRegionBuffers() {
    assert(render != nullptr);

    render->ClearVegetationRegions();
    std::vector<VegetationInstance> instances;
    for (size_t regionIndex = 0; regionIndex < _regions.size(); regionIndex++) {
        const Region &region = _regions[regionIndex];
        instances.clear();
        instances.reserve(region.plants.size());
        for (const Plant &plant : region.plants) {
            const Species &species = _species[plant.species];
            VegetationInstance instance;
            instance.pos = plant.pos;
            instance.halfWidth = static_cast<float>(species.sprite->width() / 2);
            if (plant.mirrored)
                instance.halfWidth = -instance.halfWidth;
            instance.height = static_cast<float>(species.sprite->height());
            instance.scale = plant.scale;
            instance.atlasOrigin = Vec2f(species.textureRect.x, species.textureRect.y);
            instance.atlasSize = Vec2f(species.textureRect.w, species.textureRect.h);
            instance.paletteId = static_cast<float>(species.paletteId);
            instances.push_back(instance);
        }
        render->SetVegetationRegion(regionIndex, instances);
    }
    _regionBuffersDirty = false;
}

void OutdoorVegetation::computeBounds(const std::vector<Plant> &plants, Vec3f *center, float *radius) const {
    float minX = std::numeric_limits<float>::max();
    float minY = std::numeric_limits<float>::max();
    float minZ = std::numeric_limits<float>::max();
    float maxX = std::numeric_limits<float>::lowest();
    float maxY = std::numeric_limits<float>::lowest();
    float maxZ = std::numeric_limits<float>::lowest();
    for (const Plant &plant : plants) {
        const Species &species = _species[plant.species];
        float halfWidth = 0.5f * plant.scale * species.width;
        float height = plant.scale * species.height;
        minX = std::min(minX, plant.pos.x - halfWidth);
        maxX = std::max(maxX, plant.pos.x + halfWidth);
        minY = std::min(minY, plant.pos.y - halfWidth);
        maxY = std::max(maxY, plant.pos.y + halfWidth);
        minZ = std::min(minZ, plant.pos.z);
        maxZ = std::max(maxZ, plant.pos.z + height);
    }
    *center = Vec3f((minX + maxX) * 0.5f, (minY + maxY) * 0.5f, (minZ + maxZ) * 0.5f);

    float radiusSquared = 0.0f;
    for (const Plant &plant : plants) {
        const Species &species = _species[plant.species];
        float halfWidth = 0.5f * plant.scale * species.width;
        float height = plant.scale * species.height;
        float horizontal = horizontalDistance(plant.pos, *center) + halfWidth;
        float vertical = std::max(std::abs(plant.pos.z - center->z),
                                  std::abs(plant.pos.z + height - center->z));
        radiusSquared = std::max(radiusSquared, horizontal * horizontal + vertical * vertical);
    }
    *radius = std::sqrt(radiusSquared);
}

void OutdoorVegetation::draw() {
    const float maxDistance = engine->config->graphics.VegetationDistance.value();
    if (maxDistance <= 0.0f || _regions.empty())
        return;

    const Vec3f camera(pCamera3D->vCameraPos.x, pCamera3D->vCameraPos.y, pCamera3D->vCameraPos.z);

    _regionOrder.resize(_regions.size());
    std::iota(_regionOrder.begin(), _regionOrder.end(), 0);
    std::sort(_regionOrder.begin(), _regionOrder.end(), [&](size_t left, size_t right) {
        return horizontalDistanceSquared(_regions[left].center, camera) <
               horizontalDistanceSquared(_regions[right].center, camera);
    });

    if (_atlas) {
        if (_regionBuffersDirty)
            buildRegionBuffers();

        _drawList.clear();
        const int maxPlants = maxAtlasVegetationBillboards;
        int remaining = maxPlants;
        bool limitReached = false;

        for (size_t regionIndex : _regionOrder) {
            const Region &region = _regions[regionIndex];
            if (horizontalDistance(region.center, camera) - region.radius > maxDistance)
                continue;
            if (!IsSphereInFrustum(region.center, region.radius))
                continue;

            int count = 0;
            for (const SubRegion &subRegion : region.subRegions) {
                if (horizontalDistance(subRegion.center, camera) - subRegion.radius > maxDistance)
                    continue;
                if (!IsSphereInFrustum(subRegion.center, subRegion.radius))
                    continue;
                count += subRegion.plantCount;
            }
            if (count <= 0)
                continue;
            if (count > remaining) {
                limitReached = true;
                break;
            }

            _drawList.push_back({regionIndex, region.plants.size()});
            remaining -= count;
        }

        if (limitReached && !_limitReported) {
            _limitReported = true;
            MM_WARNING("Vegetation billboard limit of {} reached, some plants are not drawn", maxPlants);
        }
        if (!_drawList.empty())
            render->DrawVegetation(_drawList, _atlas.get());
        return;
    }

    const float fadeStart = maxDistance * (1.0f - fadeFraction);
    const int maxPlants = _atlas ? maxAtlasVegetationBillboards : maxVegetationBillboards;
    int drawn = 0;
    bool limitReached = false;

    for (size_t regionIndex : _regionOrder) {
        if (limitReached)
            break;

        const Region &region = _regions[regionIndex];
        if (horizontalDistance(region.center, camera) - region.radius > maxDistance)
            continue;
        if (!IsCylinderInFrustum(region.center, region.radius))
            continue;

        for (const Plant &plant : region.plants) {
            float distance = horizontalDistance(plant.pos, camera);
            if (distance > maxDistance)
                continue;

            float growth = distance <= fadeStart ? 1.0f : (maxDistance - distance) / (maxDistance - fadeStart);
            if (growth <= 0.0f)
                continue;

            if (drawn >= maxPlants) {
                if (!_limitReported) {
                    _limitReported = true;
                    MM_WARNING("Vegetation billboard limit of {} reached, some plants are not drawn", maxPlants);
                }
                limitReached = true;
                break;
            }

            const Species &species = _species[plant.species];
            float scale = plant.scale * growth;
            BillboardFlags flags;
            if (plant.mirrored)
                flags |= BILLBOARD_MIRRORED;
            if (render->AddSceneryBillboard(species.sprite, species.paletteId, plant.pos, Vec2f(scale, scale), flags))
                drawn++;
        }
    }
}
