#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "Engine/ModHooks/StaticModelSource.h"
#include "Library/Geometry/Vec.h"
#include "Mods/ModPackage.h"

class FileSystem;

/**
 * Placement of a model on a map, as written in `models.json`.
 */
struct ModelPlacement {
    Vec3f position; // Engine world coordinates.
    float heading = 0.0f; // Degrees, 0 east and 90 north.
    float scale = 100.0f; // Engine units per glTF meter.
    bool solid = true; // Whether the model blocks party movement and acts as floor.
};

/**
 * One entry of a package `models.json`.
 */
struct ModelPackageEntry {
    std::string package;
    std::string map;
    std::string file; // Path inside the package, e.g. `models/caravela.glb`.
    std::string path; // File system path, filled by discovery.
    ModelPlacement placement;
};

/**
 * Parses the `models` array of a package `models.json`.
 *
 * Invalid entries are skipped with a log warning. Unknown fields are ignored with a warning. A malformed document
 * fails the whole call and sets `error`.
 *
 * @param text                      `models.json` contents.
 * @param package                   Package folder name, stored in the entries and used in warnings.
 * @param[out] error                Set to a human readable failure reason on failure, if not null.
 * @return                          Valid entries in file order.
 */
std::vector<ModelPackageEntry> parseModelEntries(std::string_view text, std::string_view package, std::string *error = nullptr);

/**
 * Reads `models.json` from the given packages and resolves the model file paths.
 *
 * @param fs                        File system holding the mod packages.
 * @param packages                  Packages to read, in load order.
 * @return                          Entries of all packages in load order.
 */
std::vector<ModelPackageEntry> discoverModelEntries(const FileSystem *fs, const std::vector<ModPackage> &packages);

/**
 * Static model hook backed by the `models.json` files of mod packages.
 *
 * Model files are read when the renderer asks for a map. A file that is missing or invalid is logged once and skipped,
 * and the game keeps running.
 */
class ModelPackages : public StaticModelSource {
 public:
    /**
     * @param fs                        File system holding the mod packages. Must outlive this object.
     * @param packages                  Packages to index, in load order.
     */
    ModelPackages(const FileSystem *fs, const std::vector<ModPackage> &packages);
    virtual ~ModelPackages() = default;

    /**
     * @return                          Whether no package lists any model.
     */
    [[nodiscard]] bool empty() const;

    /**
     * @param mapFileName               Map file name as stored in the map table, e.g. `out01.odm`.
     * @return                          Static models placed on the map, in load order.
     */
    virtual std::vector<StaticModel> modelsForMap(std::string_view mapFileName) override;

 private:
    struct Entry {
        ModelPackageEntry model;
        bool failed = false;
    };

 private:
    const FileSystem *_fs = nullptr;
    std::vector<Entry> _entries;
};
