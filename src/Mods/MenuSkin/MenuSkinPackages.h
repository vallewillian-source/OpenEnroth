#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "Engine/ModHooks/MenuSkinSource.h"
#include "Mods/ModPackage.h"

class FileSystem;

/**
 * Main menu images taken from the `menu` folders of mod packages.
 *
 * Package folders are indexed when this object is constructed, without decoding any PNG. Pixels are decoded when an
 * image is requested. An image that is missing, unreadable, not an 8-bit RGBA PNG or has the wrong size is logged once,
 * marked as failed and left to the fallback shape.
 */
class MenuSkinPackages final : public MenuSkinSource {
 public:
    /**
     * @param fs                        File system that holds the mod packages. Must outlive this object.
     * @param packages                  Packages to index, in load order. The last package wins on conflicts.
     */
    MenuSkinPackages(const FileSystem *fs, const std::vector<ModPackage> &packages);
    virtual ~MenuSkinPackages() = default;

    /**
     * @param piece                     Image to load.
     * @return                          Image of the exact contract size, or an empty image for the fallback shape.
     */
    virtual RgbaImage loadPiece(MenuPiece piece) override;

 private:
    struct Entry {
        std::string package;
        std::string path;
        bool present = false;
        bool failed = false;
    };

    void indexPackage(const ModPackage &package);

 private:
    const FileSystem *_fs = nullptr;
    std::array<Entry, static_cast<size_t>(std::to_underlying(MenuPiece::MENU_PIECE_COUNT))> _pieces{};
};
