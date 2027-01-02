#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "Engine/ModHooks/GroundDetailSource.h"
#include "Mods/ModPackage.h"

class FileSystem;

/**
 * Ground detail hook backed by the `chao.json` files of mod packages.
 *
 * The JSON, the PNG blobs and the decal placements are read when the renderer asks for a map. A package with a missing
 * or invalid file logs one warning and is skipped, and the game keeps running with the classic terrain.
 */
class GroundDetailPackages : public GroundDetailSource {
 public:
    /**
     * @param fs                        File system holding the mod packages. Must outlive this object.
     * @param packages                  Packages to index, in load order.
     */
    GroundDetailPackages(const FileSystem *fs, const std::vector<ModPackage> &packages);
    virtual ~GroundDetailPackages() = default;

    /**
     * @return                          Whether no package lists a ground detail file.
     */
    [[nodiscard]] bool empty() const;

    /**
     * @param mapFileName               Map file name as stored in the map table, e.g. `out01.odm`.
     * @return                          Ground detail of the map, or null when none is available.
     */
    virtual const GroundDetail *groundDetailForMap(std::string_view mapFileName) override;

 private:
    struct Entry {
        std::string package;
        std::string chaoJsonPath;
        bool loaded = false;
        bool failed = false;
        std::unique_ptr<GroundDetail> detail;
    };

    bool loadEntry(Entry *entry);

 private:
    const FileSystem *_fs = nullptr;
    std::vector<Entry> _entries;
};
