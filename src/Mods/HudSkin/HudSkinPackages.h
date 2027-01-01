#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "Engine/ModHooks/HudSkinSource.h"
#include "Mods/ModPackage.h"

class FileSystem;

/**
 * HUD panel frames taken from the `hud` folders of mod packages.
 *
 * Package folders are indexed when this object is constructed, without decoding any PNG. Pixels are decoded when a
 * frame is requested. A frame that is missing, unreadable, not an 8-bit RGBA PNG or has the wrong size is logged once,
 * marked as failed and left to the fallback shape.
 */
class HudSkinPackages final : public HudSkinSource {
 public:
    /**
     * @param fs                        File system that holds the mod packages. Must outlive this object.
     * @param packages                  Packages to index, in load order. The last package wins on conflicts.
     */
    HudSkinPackages(const FileSystem *fs, const std::vector<ModPackage> &packages);
    virtual ~HudSkinPackages() = default;

    /**
     * @param piece                     Frame to load.
     * @return                          Image of the exact contract size, or an empty image for the fallback shape.
     */
    virtual RgbaImage loadPiece(HudPiece piece) override;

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
    std::array<Entry, static_cast<size_t>(std::to_underlying(HudPiece::HUD_PIECE_COUNT))> _pieces{};
};
