#pragma once

#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "Engine/ModHooks/BitmapOverride.h"
#include "Mods/ModPackage.h"

class FileSystem;

/**
 * World bitmap replacements taken from the `bitmaps` folders of mod packages.
 *
 * Package folders are indexed when this object is constructed, without decoding any PNG. Pixels are decoded when a
 * bitmap is requested. A file that can't be read, isn't a valid PNG or has the wrong size is logged once, removed from
 * the index and the original bitmap is kept.
 */
class AssetPackBitmaps : public BitmapOverride {
 public:
    /**
     * @param fs                        File system that holds the mod packages. Must outlive this object.
     * @param packages                  Packages to index, in load order. The last package wins on conflicts.
     */
    AssetPackBitmaps(const FileSystem *fs, const std::vector<ModPackage> &packages);
    virtual ~AssetPackBitmaps() = default;

    /**
     * @return                          Whether no package provides any bitmap.
     */
    [[nodiscard]] bool empty() const;

    /**
     * @param name                      Entry name in `bitmaps.lod`, matched case-insensitively.
     * @param size                      Size of the original bitmap.
     * @return                          Replacement image with the same size, or an empty image to keep the original.
     */
    virtual RgbaImage loadBitmap(std::string_view name, Sizei size) override;

 private:
    struct FileEntry {
        std::string package;
        std::string path;
    };

    void indexPackage(const ModPackage &package);

 private:
    const FileSystem *_fs = nullptr;
    std::unordered_map<std::string, FileEntry> _filesByName;
};
