#include "GroundDetailPackages.h"

#include <algorithm>
#include <cmath>
#include <exception>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Library/FileSystem/Interface/FileSystem.h"
#include "Library/Json/Json.h"
#include "Library/Logger/Logger.h"
#include "Utility/Memory/Blob.h"
#include "Utility/String/Ascii.h"

static bool isSafeGroundFilePath(std::string_view path) {
    if (path.empty() || path.front() == '/' || path.find('\\') != std::string_view::npos)
        return false;

    size_t begin = 0;
    while (begin < path.size()) {
        size_t end = path.find('/', begin);
        std::string_view segment = path.substr(begin, end == std::string_view::npos ? std::string_view::npos : end - begin);
        if (segment.empty() || segment == "." || segment == "..")
            return false;
        if (end == std::string_view::npos)
            break;
        begin = end + 1;
    }
    return true;
}

static bool readNumber(const Json &value, float *out) {
    if (!value.is_number())
        return false;
    double number = value.get<double>();
    if (!std::isfinite(number))
        return false;
    *out = static_cast<float>(number);
    return true;
}

static bool readVec2(const Json &value, Vec2f *out) {
    if (!value.is_array() || value.size() != 2)
        return false;
    return readNumber(value[0], &out->x) && readNumber(value[1], &out->y);
}

static Blob readFileBlob(const FileSystem *fs, const std::string &path, std::string_view package) {
    try {
        return fs->read(path);
    } catch (const std::exception &e) {
        MM_WARNING("Ground detail file '{}' of mod package '{}' could not be read: {}.", path, package, e.what());
        return {};
    }
}

GroundDetailPackages::GroundDetailPackages(const FileSystem *fs, const std::vector<ModPackage> &packages) : _fs(fs) {
    if (!_fs)
        return;

    for (const ModPackage &package : packages) {
        const std::string path = package.rootPath + "/chao.json";
        if (!_fs->exists(path))
            continue;
        Entry entry;
        entry.package = package.folder;
        entry.chaoJsonPath = path;
        _entries.push_back(std::move(entry));
    }
}

bool GroundDetailPackages::empty() const {
    return _entries.empty();
}

const GroundDetail *GroundDetailPackages::groundDetailForMap(std::string_view mapFileName) {
    if (!_fs)
        return nullptr;

    const std::string mapKey = ascii::toLower(mapFileName);
    for (Entry &entry : _entries) {
        if (entry.failed)
            continue;
        if (!entry.loaded) {
            try {
                loadEntry(&entry);
            } catch (const std::exception &e) {
                MM_WARNING("Invalid ground detail '{}' of mod package '{}': {}. Skipping it.",
                           entry.chaoJsonPath, entry.package, e.what());
                entry.failed = true;
                entry.loaded = true;
            }
        }
        if (!entry.loaded || entry.failed)
            continue;
        if (entry.detail && ascii::toLower(entry.detail->map) == mapKey)
            return entry.detail.get();
    }
    return nullptr;
}

bool GroundDetailPackages::loadEntry(Entry *entry) {
    entry->loaded = true;

    Blob text = readFileBlob(_fs, entry->chaoJsonPath, entry->package);
    if (!text) {
        entry->failed = true;
        return false;
    }

    Json json;
    try {
        std::string textStr(text.str());
        json = Json::parse(textStr.begin(), textStr.end());
    } catch (const std::exception &e) {
        MM_WARNING("Invalid ground detail '{}' of mod package '{}': {}. Skipping it.",
                   entry->chaoJsonPath, entry->package, e.what());
        entry->failed = true;
        return false;
    }
    if (!json.is_object()) {
        MM_WARNING("Invalid ground detail '{}' of mod package '{}': root must be an object. Skipping it.",
                   entry->chaoJsonPath, entry->package);
        entry->failed = true;
        return false;
    }

    const std::string root = "mods/" + entry->package + "/";
    auto fail = [&](const std::string &reason) {
        MM_WARNING("Invalid ground detail '{}' of mod package '{}': {}. Skipping it.",
                   entry->chaoJsonPath, entry->package, reason);
        entry->failed = true;
        return false;
    };

    auto detail = std::make_unique<GroundDetail>();
    if (!json.contains("map") || !json["map"].is_string())
        return fail("missing 'map'");
    detail->map = json["map"].get<std::string>();

    if (json.contains("cell_m"))
        readNumber(json["cell_m"], &detail->cellMeters);

    if (!json.contains("splat") || !json["splat"].is_object())
        return fail("missing 'splat'");
    const Json &splat = json["splat"];
    if (!splat.contains("file") || !splat["file"].is_string() || !splat.contains("gravel") || !splat["gravel"].is_string())
        return fail("splat needs 'file' and 'gravel'");
    std::string splatFile = splat["file"].get<std::string>();
    std::string gravelFile = splat["gravel"].get<std::string>();
    if (!isSafeGroundFilePath(splatFile) || !isSafeGroundFilePath(gravelFile))
        return fail("unsafe splat file path");
    if (!splat.contains("width") || !splat.contains("height") || !splat.contains("origin") || !splat.contains("size"))
        return fail("splat needs width, height, origin and size");
    detail->splatWidth = splat["width"].get<int>();
    detail->splatHeight = splat["height"].get<int>();
    if (detail->splatWidth <= 0 || detail->splatHeight <= 0)
        return fail("splat size must be positive");
    if (!readVec2(splat["origin"], &detail->origin) || !readVec2(splat["size"], &detail->size) ||
        detail->size.x <= 0.0f || detail->size.y <= 0.0f)
        return fail("invalid splat origin or size");
    detail->splatRgbaPng = readFileBlob(_fs, root + splatFile, entry->package);
    detail->gravelPng = readFileBlob(_fs, root + gravelFile, entry->package);
    if (!detail->splatRgbaPng || !detail->gravelPng)
        return fail("missing splat PNG");

    if (!json.contains("materials") || !json["materials"].is_array() || json["materials"].size() != 5)
        return fail("materials must be an array of 5 entries");
    for (int index = 0; index < 5; index++) {
        const Json &item = json["materials"][index];
        if (!item.is_object())
            return fail("material entry must be an object");
        GroundMaterialDef material;
        if (item.contains("name") && item["name"].is_string())
            material.name = item["name"].get<std::string>();
        if (item.contains("tile_m"))
            readNumber(item["tile_m"], &material.tileMeters);
        if (item.contains("layer") && item["layer"].get<int>() != index)
            return fail("material layers must be in order 0..4");
        if (material.tileMeters <= 0.0f)
            return fail("material tile_m must be positive");
        if (!item.contains("albedo") || !item.contains("normal") || !item.contains("roughness") ||
            !item["albedo"].is_string() || !item["normal"].is_string() || !item["roughness"].is_string())
            return fail("material needs albedo, normal and roughness files");
        std::string albedoFile = item["albedo"].get<std::string>();
        std::string normalFile = item["normal"].get<std::string>();
        std::string roughnessFile = item["roughness"].get<std::string>();
        if (!isSafeGroundFilePath(albedoFile) || !isSafeGroundFilePath(normalFile) || !isSafeGroundFilePath(roughnessFile))
            return fail("unsafe material file path");
        material.albedoPng = readFileBlob(_fs, root + albedoFile, entry->package);
        material.normalPng = readFileBlob(_fs, root + normalFile, entry->package);
        material.roughnessPng = readFileBlob(_fs, root + roughnessFile, entry->package);
        if (!material.albedoPng || !material.normalPng || !material.roughnessPng)
            return fail("missing material PNG");
        detail->materials.push_back(std::move(material));
    }

    if (json.contains("decals") && json["decals"].is_object()) {
        const Json &decals = json["decals"];
        if (decals.contains("layers") && decals["layers"].is_array()) {
            for (const Json &item : decals["layers"]) {
                if (!item.is_object())
                    continue;
                GroundDecalLayerDef layer;
                if (item.contains("type") && item["type"].is_string())
                    layer.type = item["type"].get<std::string>();
                if (item.contains("layer"))
                    layer.layer = item["layer"].get<int>();
                if (item.contains("width_m"))
                    readNumber(item["width_m"], &layer.widthMeters);
                if (item.contains("height_m"))
                    readNumber(item["height_m"], &layer.heightMeters);
                if (layer.layer < 0 || layer.layer > 3 || layer.widthMeters <= 0.0f || layer.heightMeters <= 0.0f)
                    return fail("invalid decal layer");
                if (!item.contains("file") || !item["file"].is_string())
                    return fail("decal layer needs 'file'");
                std::string file = item["file"].get<std::string>();
                if (!isSafeGroundFilePath(file))
                    return fail("unsafe decal file path");
                layer.png = readFileBlob(_fs, root + file, entry->package);
                if (!layer.png)
                    return fail("missing decal PNG");
                detail->decals.push_back(std::move(layer));
            }
        }
        if (decals.contains("placements") && decals["placements"].is_array()) {
            for (const Json &item : decals["placements"]) {
                if (!item.is_object())
                    continue;
                GroundDecalPlacement placement;
                if (item.contains("layer")) {
                    placement.layer = item["layer"].get<int>();
                } else if (item.contains("type") && item["type"].is_string()) {
                    std::string type = item["type"].get<std::string>();
                    for (const GroundDecalLayerDef &layer : detail->decals) {
                        if (layer.type == type) {
                            placement.layer = layer.layer;
                            break;
                        }
                    }
                }
                if (placement.layer < 0 || placement.layer > 3)
                    continue;
                if (!item.contains("x") || !item.contains("y") ||
                    !readNumber(item["x"], &placement.position.x) || !readNumber(item["y"], &placement.position.y))
                    continue;
                if (item.contains("rotation"))
                    readNumber(item["rotation"], &placement.rotationDeg);
                if (item.contains("scale")) {
                    readNumber(item["scale"], &placement.scale);
                    if (placement.scale <= 0.0f)
                        placement.scale = 1.0f;
                }
                placement.opacity = 1.0f;
                if (item.contains("opacity"))
                    readNumber(item["opacity"], &placement.opacity);
                placement.opacity = std::clamp(placement.opacity, 0.0f, 1.0f);
                detail->placements.push_back(placement);
            }
        }
    }

    entry->detail = std::move(detail);
    return true;
}
