#include "AssetPackBitmaps.h"

#include <algorithm>
#include <exception>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Library/FileSystem/Interface/FileSystem.h"
#include "Library/Image/Png.h"
#include "Library/Logger/Logger.h"
#include "Utility/String/Ascii.h"
#include "Utility/String/Format.h"

static std::string describeSize(Sizei size) {
    return fmt::format("{}x{}", size.w, size.h);
}

AssetPackBitmaps::AssetPackBitmaps(const FileSystem *fs, const std::vector<ModPackage> &packages) : _fs(fs) {
    if (!_fs)
        return;

    for (const ModPackage &package : packages)
        indexPackage(package);
}

bool AssetPackBitmaps::empty() const {
    return _filesByName.empty();
}

RgbaImage AssetPackBitmaps::loadBitmap(std::string_view name, Sizei size) {
    const std::string key = ascii::toLower(name);
    auto it = _filesByName.find(key);
    if (it == _filesByName.end())
        return {};

    const FileEntry entry = it->second;
    Blob data;
    try {
        data = _fs->read(entry.path);
    } catch (const std::exception &e) {
        MM_WARNING("Bitmap '{}' from mod package '{}' could not be read: {}. Expected size {}, keeping the original bitmap.",
                   entry.path, entry.package, e.what(), describeSize(size));
        _filesByName.erase(it);
        return {};
    }

    RgbaImage image;
    try {
        image = png::decode(data);
    } catch (const std::exception &e) {
        std::string foundSize = "unreadable";
        try {
            foundSize = describeSize(png::decodeSize(data));
        } catch (const std::exception &) {
        }
        MM_WARNING("Bitmap '{}' from mod package '{}' is not a valid PNG: {}. Expected size {}, found {}. Keeping the original bitmap.",
                   entry.path, entry.package, e.what(), describeSize(size), foundSize);
        _filesByName.erase(it);
        return {};
    }

    if (image.size() != size) {
        MM_WARNING("Bitmap '{}' from mod package '{}' has size {}, expected size {}. Keeping the original bitmap.",
                   entry.path, entry.package, describeSize(image.size()), describeSize(size));
        _filesByName.erase(it);
        return {};
    }

    return image;
}

void AssetPackBitmaps::indexPackage(const ModPackage &package) {
    const std::string bitmapsPath = package.rootPath + "/bitmaps";
    if (!_fs->exists(bitmapsPath))
        return;

    std::vector<DirectoryEntry> entries;
    try {
        _fs->ls(bitmapsPath, &entries);
    } catch (const std::exception &e) {
        MM_WARNING("Could not list bitmap folder '{}' of mod package '{}': {}. Skipping it.", bitmapsPath, package.folder, e.what());
        return;
    }

    std::sort(entries.begin(), entries.end());
    std::unordered_map<std::string, std::string> indexedInPackage;
    for (const DirectoryEntry &entry : entries) {
        if (entry.type != FILE_REGULAR)
            continue;

        const std::string lowered = ascii::toLower(entry.name);
        if (!lowered.ends_with(".png"))
            continue;

        const std::string bitmapName = lowered.substr(0, lowered.size() - 4);
        if (bitmapName.empty())
            continue;

        auto [seenIt, inserted] = indexedInPackage.emplace(bitmapName, entry.name);
        if (!inserted) {
            MM_WARNING("Mod package '{}' has more than one bitmap file for '{}' differing only in case: '{}' and '{}'. Using '{}'.",
                       package.folder, bitmapName, seenIt->second, entry.name, seenIt->second);
            continue;
        }

        const FileEntry file{package.folder, bitmapsPath + "/" + entry.name};
        auto it = _filesByName.find(bitmapName);
        if (it != _filesByName.end()) {
            MM_WARNING("Bitmap '{}' from mod package '{}' overrides the file from mod package '{}'.",
                       bitmapName, package.folder, it->second.package);
            it->second = file;
        } else {
            _filesByName.emplace(bitmapName, file);
        }
    }
}
