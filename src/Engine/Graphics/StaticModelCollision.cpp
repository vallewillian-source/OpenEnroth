#include "StaticModelCollision.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <exception>
#include <limits>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Engine/ModHooks/StaticModelSource.h"

#include "Library/Logger/Logger.h"

static constexpr float gridCellSize = 256.0f;
static constexpr int cellBias = 1 << 20;
static constexpr uint64_t cellMask = (1ULL << 21) - 1;

static bool containsXY(const StaticModelCollisionTriangle &tri, float x, float y) {
    float d0 = (tri.v1.x - tri.v0.x) * (y - tri.v0.y) - (tri.v1.y - tri.v0.y) * (x - tri.v0.x);
    float d1 = (tri.v2.x - tri.v1.x) * (y - tri.v1.y) - (tri.v2.y - tri.v1.y) * (x - tri.v1.x);
    float d2 = (tri.v0.x - tri.v2.x) * (y - tri.v2.y) - (tri.v0.y - tri.v2.y) * (x - tri.v2.x);
    bool hasNeg = d0 < 0.0f || d1 < 0.0f || d2 < 0.0f;
    bool hasPos = d0 > 0.0f || d1 > 0.0f || d2 > 0.0f;
    return !(hasNeg && hasPos);
}

static Vec3f transformModelPosition(const StaticModel &model, Vec3f position) {
    position = position * model.scale;
    float angle = (model.heading - 90.0f) * static_cast<float>(M_PI) / 180.0f;
    float c = std::cos(angle);
    float s = std::sin(angle);
    return Vec3f(position.x * c - position.y * s, position.x * s + position.y * c, position.z) + model.position;
}

int StaticModelCollision::cellCoord(float value) {
    return static_cast<int>(std::floor(value / gridCellSize));
}

uint64_t StaticModelCollision::packCell(int x, int y, int z) {
    uint64_t ux = static_cast<uint64_t>(x + cellBias);
    uint64_t uy = static_cast<uint64_t>(y + cellBias);
    uint64_t uz = static_cast<uint64_t>(z + cellBias);
    assert(ux <= cellMask && uy <= cellMask && uz <= cellMask);
    return (ux << 42) | (uy << 21) | uz;
}

void StaticModelCollision::load(StaticModelSource *source, std::string_view mapFileName) {
    clear();
    if (!source)
        return;

    std::vector<StaticModel> models;
    try {
        models = source->modelsForMap(mapFileName);
    } catch (const std::exception &e) {
        MM_WARNING("Failed to load static models for collision on map '{}': {}.", mapFileName, e.what());
        return;
    }

    build(models);
}

void StaticModelCollision::clear() {
    std::vector<StaticModelCollisionTriangle>().swap(_triangles);
    std::vector<Cell>().swap(_cells);
    std::vector<uint32_t>().swap(_cellTriangles);
}

bool StaticModelCollision::empty() const {
    return _triangles.empty();
}

void StaticModelCollision::build(const std::vector<StaticModel> &models) {
    size_t triangleCapacity = 0;
    for (const StaticModel &model : models) {
        for (const StaticModelBatch &batch : model.batches) {
            if (batch.material >= 0 && batch.material < static_cast<int>(model.materials.size()))
                triangleCapacity += batch.vertices.size() / 3;
        }
    }
    _triangles.reserve(triangleCapacity);

    std::unordered_map<uint64_t, std::vector<uint32_t>> buckets;
    buckets.reserve(4096);

    for (const StaticModel &model : models) {
        if (!model.solid)
            continue;
        for (const StaticModelBatch &batch : model.batches) {
            if (batch.vertices.empty() || batch.material < 0 ||
                batch.material >= static_cast<int>(model.materials.size()))
                continue;

            for (size_t i = 0; i + 2 < batch.vertices.size(); i += 3) {
                Vec3f a = transformModelPosition(model, batch.vertices[i].position);
                Vec3f b = transformModelPosition(model, batch.vertices[i + 1].position);
                Vec3f c = transformModelPosition(model, batch.vertices[i + 2].position);
                Vec3f faceNormal = cross(b - a, c - a);
                float area2 = faceNormal.length();
                if (area2 < 1e-6f)
                    continue;

                StaticModelCollisionTriangle triangle;
                triangle.v0 = a;
                triangle.v1 = b;
                triangle.v2 = c;
                triangle.normal = faceNormal / area2;
                triangle.maxZ = std::max({a.z, b.z, c.z});

                assert(_triangles.size() < std::numeric_limits<uint32_t>::max());
                uint32_t index = static_cast<uint32_t>(_triangles.size());
                _triangles.push_back(triangle);

                int x0 = cellCoord(std::min({a.x, b.x, c.x}));
                int x1 = cellCoord(std::max({a.x, b.x, c.x}));
                int y0 = cellCoord(std::min({a.y, b.y, c.y}));
                int y1 = cellCoord(std::max({a.y, b.y, c.y}));
                int z0 = cellCoord(std::min({a.z, b.z, c.z}));
                int z1 = cellCoord(std::max({a.z, b.z, c.z}));
                for (int z = z0; z <= z1; z++) {
                    for (int y = y0; y <= y1; y++) {
                        for (int x = x0; x <= x1; x++)
                            buckets[packCell(x, y, z)].push_back(index);
                    }
                }
            }
        }
    }

    std::vector<std::pair<uint64_t, std::vector<uint32_t>>> sortedBuckets;
    sortedBuckets.reserve(buckets.size());
    for (auto &entry : buckets)
        sortedBuckets.emplace_back(entry.first, std::move(entry.second));
    std::sort(sortedBuckets.begin(), sortedBuckets.end(), [](const auto &l, const auto &r) {
        return l.first < r.first;
    });

    size_t cellTriangleCount = 0;
    for (const auto &entry : sortedBuckets)
        cellTriangleCount += entry.second.size();

    _cells.reserve(sortedBuckets.size());
    _cellTriangles.reserve(cellTriangleCount);
    for (auto &entry : sortedBuckets) {
        Cell cell;
        cell.key = entry.first;
        cell.first = static_cast<uint32_t>(_cellTriangles.size());
        cell.count = static_cast<uint32_t>(entry.second.size());
        _cells.push_back(cell);
        _cellTriangles.insert(_cellTriangles.end(), entry.second.begin(), entry.second.end());
    }
}

bool StaticModelCollision::floorHeight(const Vec3f &pos, float minHeight, float maxHeight, float *outHeight) const {
    if (_triangles.empty() || maxHeight < minHeight)
        return false;

    BBoxf box;
    box.x1 = box.x2 = pos.x;
    box.y1 = box.y2 = pos.y;
    box.z1 = minHeight;
    box.z2 = maxHeight;

    bool found = false;
    float best = minHeight;
    forEachTriangle(box, [&](const StaticModelCollisionTriangle &tri) {
        if (tri.normal.z < staticModelWalkableNormalZ)
            return;
        if (!containsXY(tri, pos.x, pos.y))
            return;

        float height = (dot(tri.normal, tri.v0) - tri.normal.x * pos.x - tri.normal.y * pos.y) / tri.normal.z;
        if (height < minHeight || height > maxHeight)
            return;

        if (!found || height > best) {
            found = true;
            best = height;
        }
    });

    if (found)
        *outHeight = best;
    return found;
}
