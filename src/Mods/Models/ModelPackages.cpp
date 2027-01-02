#include "ModelPackages.h"

#include <cmath>
#include <exception>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Library/FileSystem/Interface/FileSystem.h"
#include "Library/Json/Json.h"
#include "Library/Logger/Logger.h"
#include "Utility/Memory/Blob.h"
#include "Utility/String/Ascii.h"

#include "GlbReader.h"

static bool isKnownEntryField(std::string_view key) {
    static constexpr std::string_view knownFields[] = {"map", "file", "position", "heading", "scale", "solid"};
    for (std::string_view field : knownFields) {
        if (key == field)
            return true;
    }
    return false;
}

static bool isSafeModelFilePath(std::string_view path) {
    static constexpr std::string_view prefix = "models/";
    if (!path.starts_with(prefix) || path.size() == prefix.size() || path.ends_with('/') ||
        path.find('\\') != std::string_view::npos)
        return false;

    size_t begin = prefix.size();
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

std::vector<ModelPackageEntry> parseModelEntries(std::string_view text, std::string_view package, std::string *error) {
    auto fail = [error](std::string message) {
        if (error)
            *error = std::move(message);
        return std::vector<ModelPackageEntry>();
    };

    Json json;
    try {
        json = Json::parse(text.begin(), text.end());
    } catch (const std::exception &e) {
        return fail(std::string("invalid JSON: ") + e.what());
    }

    if (!json.is_object())
        return fail("root must be a JSON object");

    for (const auto &item : json.items()) {
        if (item.key() != "models")
            MM_WARNING("Unknown field '{}' in models.json of mod package '{}'. The field is ignored.", item.key(), package);
    }

    if (!json.contains("models"))
        return fail("missing required field 'models'");
    if (!json["models"].is_array())
        return fail("field 'models' must be an array");

    std::vector<ModelPackageEntry> result;
    int entryNumber = 0;
    for (const Json &item : json["models"]) {
        entryNumber++;
        if (!item.is_object()) {
            MM_WARNING("Entry {} in models.json of mod package '{}' is not an object. Skipping it.", entryNumber, package);
            continue;
        }

        for (const auto &field : item.items()) {
            if (!isKnownEntryField(field.key())) {
                MM_WARNING("Unknown field '{}' in entry {} of models.json of mod package '{}'. The field is ignored.",
                           field.key(), entryNumber, package);
            }
        }

        ModelPackageEntry entry;
        entry.package = std::string(package);

        if (!item.contains("map") || !item["map"].is_string() || item["map"].get<std::string>().empty()) {
            MM_WARNING("Entry {} in models.json of mod package '{}' has no valid 'map'. Skipping it.", entryNumber, package);
            continue;
        }
        entry.map = item["map"].get<std::string>();

        if (!item.contains("file") || !item["file"].is_string()) {
            MM_WARNING("Entry {} in models.json of mod package '{}' has no valid 'file'. Skipping it.", entryNumber, package);
            continue;
        }
        entry.file = item["file"].get<std::string>();
        if (!isSafeModelFilePath(entry.file)) {
            MM_WARNING("Entry {} in models.json of mod package '{}' has invalid file path '{}'. Paths must be relative "
                       "paths inside the models folder. Skipping it.", entryNumber, package, entry.file);
            continue;
        }

        if (!item.contains("position") || !item["position"].is_array() || item["position"].size() != 3 ||
            !readNumber(item["position"][0], &entry.placement.position.x) ||
            !readNumber(item["position"][1], &entry.placement.position.y) ||
            !readNumber(item["position"][2], &entry.placement.position.z)) {
            MM_WARNING("Entry {} in models.json of mod package '{}' has no valid 'position'. Skipping it.", entryNumber, package);
            continue;
        }

        if (!item.contains("heading") || !readNumber(item["heading"], &entry.placement.heading)) {
            MM_WARNING("Entry {} in models.json of mod package '{}' has no valid 'heading'. Skipping it.", entryNumber, package);
            continue;
        }

        if (!item.contains("scale") || !readNumber(item["scale"], &entry.placement.scale) || entry.placement.scale <= 0.0f) {
            MM_WARNING("Entry {} in models.json of mod package '{}' has no valid 'scale'. Skipping it.", entryNumber, package);
            continue;
        }

        if (item.contains("solid")) {
            if (item["solid"].is_boolean()) {
                entry.placement.solid = item["solid"].get<bool>();
            } else {
                MM_WARNING("Entry {} in models.json of mod package '{}' has a non-boolean 'solid'. Using true.", entryNumber, package);
            }
        }

        result.push_back(std::move(entry));
    }

    return result;
}

std::vector<ModelPackageEntry> discoverModelEntries(const FileSystem *fs, const std::vector<ModPackage> &packages) {
    std::vector<ModelPackageEntry> result;
    if (!fs)
        return result;

    for (const ModPackage &package : packages) {
        const std::string modelsPath = package.rootPath + "/models.json";
        if (!fs->exists(modelsPath))
            continue;

        Blob text;
        try {
            text = fs->read(modelsPath);
        } catch (const std::exception &e) {
            MM_WARNING("Failed to read '{}' of mod package '{}': {}. Skipping its models.", modelsPath, package.folder, e.what());
            continue;
        }

        std::string error;
        std::vector<ModelPackageEntry> entries = parseModelEntries(text.str(), package.folder, &error);
        if (!error.empty()) {
            MM_WARNING("Invalid model list '{}' of mod package '{}': {}. Skipping its models.", modelsPath, package.folder, error);
            continue;
        }

        for (ModelPackageEntry &entry : entries) {
            entry.path = package.rootPath + "/" + entry.file;
            result.push_back(std::move(entry));
        }
    }

    return result;
}

ModelPackages::ModelPackages(const FileSystem *fs, const std::vector<ModPackage> &packages) : _fs(fs) {
    if (!_fs)
        return;

    for (ModelPackageEntry &model : discoverModelEntries(_fs, packages))
        _entries.push_back({std::move(model)});
}

bool ModelPackages::empty() const {
    return _entries.empty();
}

std::vector<StaticModel> ModelPackages::modelsForMap(std::string_view mapFileName) {
    std::vector<StaticModel> models;
    if (!_fs)
        return models;

    const std::string mapKey = ascii::toLower(mapFileName);
    for (Entry &entry : _entries) {
        if (entry.failed || ascii::toLower(entry.model.map) != mapKey)
            continue;

        Blob data;
        try {
            data = _fs->read(entry.model.path);
        } catch (const std::exception &e) {
            MM_WARNING("Static model file '{}' from mod package '{}' could not be read: {}. Ignoring the model.",
                       entry.model.path, entry.model.package, e.what());
            entry.failed = true;
            continue;
        }

        std::string error;
        std::optional<StaticModel> model;
        try {
            model = parseGlbModel(data, entry.model.placement, entry.model.path, &error);
        } catch (const std::exception &e) {
            error = e.what();
        }
        if (!model) {
            MM_WARNING("Static model file '{}' from mod package '{}' is not supported: {}. Ignoring the model.",
                       entry.model.path, entry.model.package, error);
            entry.failed = true;
            continue;
        }

        models.push_back(std::move(*model));
    }

    return models;
}
