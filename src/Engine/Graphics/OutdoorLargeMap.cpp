#include "OutdoorLargeMap.h"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string_view>
#include <vector>

#include "Outdoor.h"
#include "Engine/Objects/Decoration.h"
#include "Engine/Tables/TileTable.h"

#include "Utility/Exception.h"
#include "Utility/Memory/Blob.h"

static constexpr std::string_view largeMapMarker = "OE1567-LARGE-430";
static constexpr std::string_view largeMapU16Marker = "OE1567-LARGE-U16";

static constexpr size_t descriptionOffset = 64;
static constexpr size_t textFieldSize = 32;
static constexpr size_t cellsOffset = 176;
static constexpr size_t startXOffset = 180;
static constexpr size_t startYOffset = 184;
static constexpr size_t startZOffset = 188;
static constexpr size_t startYawOffset = 192;
static constexpr size_t heightMapOffset = 196;

template <class T>
static T readAt(const Blob &blob, size_t offset) {
    assert(offset + sizeof(T) <= blob.size());
    T result;
    std::memcpy(&result, static_cast<const char *>(blob.data()) + offset, sizeof(T));
    return result;
}

static std::string_view descriptionOf(const Blob &odmBlob) {
    if (odmBlob.size() < descriptionOffset + textFieldSize)
        return {};
    return std::string_view(static_cast<const char *>(odmBlob.data()) + descriptionOffset, textFieldSize);
}

static bool hasU16Heights(const Blob &odmBlob) {
    return descriptionOf(odmBlob).starts_with(largeMapU16Marker);
}

bool isLargeOutdoorMap(const Blob &odmBlob) {
    std::string_view description = descriptionOf(odmBlob);
    return description.starts_with(largeMapMarker) || description.starts_with(largeMapU16Marker);
}

bool readLargeOutdoorMapStart(const Blob &odmBlob, Vec3f *startPos, int *startYaw) {
    if (!isLargeOutdoorMap(odmBlob) || odmBlob.size() < heightMapOffset)
        return false;
    *startPos = Vec3f(readAt<int32_t>(odmBlob, startXOffset), readAt<int32_t>(odmBlob, startYOffset),
                      readAt<int32_t>(odmBlob, startZOffset));
    *startYaw = readAt<int32_t>(odmBlob, startYawOffset);
    return true;
}

void reconstructLargeOutdoorMap(const Blob &odmBlob, OutdoorLocation *dst) {
    if (!isLargeOutdoorMap(odmBlob) || odmBlob.size() < heightMapOffset)
        throw Exception("Not a large outdoor map");

    int cells = static_cast<int>(readAt<uint32_t>(odmBlob, cellsOffset));
    if (cells <= 127 || cells > 512)
        throw Exception("Unsupported large map size: {} cells", cells);

    size_t heightCount = static_cast<size_t>(cells + 1) * (cells + 1);
    size_t tileCount = static_cast<size_t>(cells) * cells;
    bool wideHeights = hasU16Heights(odmBlob);
    size_t heightSize = heightCount * (wideHeights ? sizeof(uint16_t) : sizeof(uint8_t));
    size_t tileMapOffset = heightMapOffset + heightSize;
    size_t countsOffset = tileMapOffset + tileCount * sizeof(uint16_t) + tileCount;
    if (countsOffset + 5 * sizeof(uint32_t) > odmBlob.size())
        throw Exception("Truncated large outdoor map");
    if (readAt<uint32_t>(odmBlob, countsOffset) != 0 || readAt<uint32_t>(odmBlob, countsOffset + 4) != 0)
        throw Exception("Large outdoor maps must not carry models or decorations");

    const char *data = static_cast<const char *>(odmBlob.data());
    const uint8_t *heightData = reinterpret_cast<const uint8_t *>(data + heightMapOffset);
    std::vector<uint16_t> heights(heightCount);
    if (wideHeights) {
        for (size_t i = 0; i < heightCount; i++)
            heights[i] = static_cast<uint16_t>(heightData[2 * i] | (heightData[2 * i + 1] << 8));
    } else {
        for (size_t i = 0; i < heightCount; i++)
            heights[i] = static_cast<uint16_t>(heightData[i] * 32);
    }
    std::vector<uint16_t> tiles(tileCount);
    std::memcpy(tiles.data(), data + tileMapOffset, tileCount * sizeof(uint16_t));
    int tileTableSize = pTileTable->tileCount();
    for (uint16_t tile : tiles) {
        if (tile > std::numeric_limits<int16_t>::max() || tile >= tileTableSize)
            throw Exception("Large outdoor map has tile id {} outside the tile table of {} tiles", tile, tileTableSize);
    }
    dst->pTerrain.loadLarge(cells, heights, tiles);

    dst->pBModels.clear();
    dst->vertices.clear();
    dst->faces.clear();
    dst->pSpawnPoints.clear();
    dst->pFaceIDLIST.clear();
    dst->pOMAP.fill(0);
    pLevelDecorations.clear();
    dst->sky_texture_filename = "plansky3";
    readLargeOutdoorMapStart(odmBlob, &dst->largeMapStartPos, &dst->largeMapStartYaw);
}
