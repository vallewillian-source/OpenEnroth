#include "MenuSkinPackages.h"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Library/FileSystem/Interface/FileSystem.h"
#include "Library/Image/Png.h"
#include "Library/Logger/Logger.h"
#include "Utility/Memory/Blob.h"
#include "Utility/String/Ascii.h"
#include "Utility/String/Format.h"

static std::string describeSize(Sizei size) {
    return fmt::format("{}x{}", size.w, size.h);
}

static int menuPieceIndexByName(std::string_view fileName) {
    for (size_t i = 0; i < menuPieceTable.size(); i++) {
        if (menuPieceTable[i].fileName == fileName)
            return static_cast<int>(i);
    }
    return -1;
}

static bool readPngHeader(const Blob &data, int *bitDepth, int *colorType) {
    if (data.size() < 33)
        return false;

    const unsigned char *bytes = static_cast<const unsigned char *>(data.data());
    if (bytes[12] != 'I' || bytes[13] != 'H' || bytes[14] != 'D' || bytes[15] != 'R')
        return false;

    *bitDepth = bytes[24];
    *colorType = bytes[25];
    return true;
}

MenuSkinPackages::MenuSkinPackages(const FileSystem *fs, const std::vector<ModPackage> &packages) : _fs(fs) {
    if (!_fs)
        return;

    for (const ModPackage &package : packages)
        indexPackage(package);
}

RgbaImage MenuSkinPackages::loadPiece(MenuPiece piece) {
    const size_t index = static_cast<size_t>(piece);
    if (index >= _pieces.size() || !_fs)
        return {};

    const MenuPieceInfo &info = menuPieceInfo(piece);
    Entry &entry = _pieces[index];
    if (entry.failed)
        return {};
    if (!entry.present) {
        MM_WARNING("Main menu image '{}' was not found in any mod package. Using the fallback shape.", info.fileName);
        entry.failed = true;
        return {};
    }

    Blob data;
    try {
        data = _fs->read(entry.path);
    } catch (const std::exception &e) {
        MM_WARNING("Main menu image '{}' from mod package '{}' could not be read: {}. Using the fallback shape.",
                   entry.path, entry.package, e.what());
        entry.failed = true;
        return {};
    }

    if (!png::detect(data)) {
        MM_WARNING("Main menu image '{}' from mod package '{}' is not a valid PNG. Using the fallback shape.",
                   entry.path, entry.package);
        entry.failed = true;
        return {};
    }

    int bitDepth = 0;
    int colorType = 0;
    if (!readPngHeader(data, &bitDepth, &colorType)) {
        MM_WARNING("Main menu image '{}' from mod package '{}' is not a valid PNG: missing IHDR chunk. Using the fallback shape.",
                   entry.path, entry.package);
        entry.failed = true;
        return {};
    }
    if (bitDepth != 8 || colorType != 6) {
        MM_WARNING("Main menu image '{}' from mod package '{}' is not an 8-bit RGBA PNG: bit depth {}, color type {}. Using the fallback shape.",
                   entry.path, entry.package, bitDepth, colorType);
        entry.failed = true;
        return {};
    }

    RgbaImage image;
    try {
        image = png::decode(data);
    } catch (const std::exception &e) {
        MM_WARNING("Main menu image '{}' from mod package '{}' is not a valid PNG: {}. Using the fallback shape.",
                   entry.path, entry.package, e.what());
        entry.failed = true;
        return {};
    }

    if (image.size() != info.size) {
        MM_WARNING("Main menu image '{}' from mod package '{}' has size {}, expected {}. Using the fallback shape.",
                   entry.path, entry.package, describeSize(image.size()), describeSize(info.size));
        entry.failed = true;
        return {};
    }

    return image;
}

void MenuSkinPackages::indexPackage(const ModPackage &package) {
    const std::string menuPath = package.rootPath + "/menu";
    if (!_fs->exists(menuPath))
        return;

    std::vector<DirectoryEntry> entries;
    try {
        _fs->ls(menuPath, &entries);
    } catch (const std::exception &e) {
        MM_WARNING("Could not list menu folder '{}' of mod package '{}': {}. Skipping it.", menuPath, package.folder, e.what());
        return;
    }

    std::sort(entries.begin(), entries.end());
    std::unordered_map<int, std::string> indexedInPackage;
    for (const DirectoryEntry &entry : entries) {
        if (entry.type != FILE_REGULAR)
            continue;

        const std::string lowered = ascii::toLower(entry.name);
        if (!lowered.ends_with(".png"))
            continue;

        const int pieceIndex = menuPieceIndexByName(lowered);
        if (pieceIndex < 0) {
            MM_WARNING("Unknown main menu image '{}' in mod package '{}'. The file is ignored.", entry.name, package.folder);
            continue;
        }

        auto [seenIt, inserted] = indexedInPackage.emplace(pieceIndex, entry.name);
        if (!inserted) {
            MM_WARNING("Mod package '{}' has more than one main menu image file for '{}' differing only in case: '{}' and '{}'. Using '{}'.",
                       package.folder, menuPieceTable[pieceIndex].fileName, seenIt->second, entry.name, seenIt->second);
            continue;
        }

        Entry &destination = _pieces[pieceIndex];
        if (destination.present) {
            MM_WARNING("Main menu image '{}' from mod package '{}' overrides the file from mod package '{}'.",
                       menuPieceTable[pieceIndex].fileName, package.folder, destination.package);
        }
        destination.package = package.folder;
        destination.path = menuPath + "/" + entry.name;
        destination.present = true;
        destination.failed = false;
    }

    if (!indexedInPackage.empty())
        MM_INFO("Mod package '{}' provides {} main menu images from '{}'.", package.folder, indexedInPackage.size(), menuPath);
}
