#include <algorithm>
#include <cctype>
#include <exception>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

#include "Library/FileSystem/Interface/FileSystem.h"
#include "Library/Logger/Logger.h"

#include "ModPackage.h"

static std::string_view trimEntry(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front())))
        s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back())))
        s.remove_suffix(1);
    return s;
}

static bool isSupportedFolder(std::string_view name) {
    std::string lowered(name);
    std::transform(lowered.begin(), lowered.end(), lowered.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return lowered == "bitmaps" || lowered == "ground" || lowered == "hud" || lowered == "menu" || lowered == "models";
}

std::vector<std::string> parseModPackageList(std::string_view list) {
    std::vector<std::string> result;
    std::unordered_set<std::string> seen;

    size_t begin = 0;
    while (begin <= list.size()) {
        const size_t end = list.find(',', begin);
        const std::string_view entry = trimEntry(list.substr(begin, end == std::string_view::npos ? std::string_view::npos : end - begin));
        if (!entry.empty() && seen.emplace(entry).second)
            result.emplace_back(entry);
        if (end == std::string_view::npos)
            break;
        begin = end + 1;
    }

    return result;
}

std::vector<ModPackage> discoverModPackages(const FileSystem *fs, const std::vector<std::string> &packages) {
    std::vector<ModPackage> result;
    if (!fs)
        return result;

    std::unordered_set<std::string> seen;
    for (const std::string &name : packages) {
        if (!seen.insert(name).second)
            continue;

        if (!isValidModId(name)) {
            MM_WARNING("Skipping mod package '{}'. Package names must be plain folder names with lowercase letters, digits and hyphens.", name);
            continue;
        }

        ModPackage pkg;
        pkg.folder = name;
        pkg.rootPath = "mods/" + name;
        const std::string manifestPath = pkg.rootPath + "/mod.json";

        if (!fs->exists(manifestPath)) {
            MM_WARNING("Mod package '{}' was not found at '{}'. Skipping it.", name, manifestPath);
            continue;
        }

        std::string error;
        std::optional<ModManifest> manifest;
        try {
            manifest = parseModManifest(fs->read(manifestPath).str(), name, &error);
        } catch (const std::exception &e) {
            MM_WARNING("Failed to read mod manifest at '{}': {}. Skipping mod package '{}'.", manifestPath, e.what(), name);
            continue;
        }
        if (!manifest) {
            MM_WARNING("Invalid mod manifest at '{}': {}. Skipping mod package '{}'.", manifestPath, error, name);
            continue;
        }
        pkg.manifest = std::move(*manifest);

        std::vector<DirectoryEntry> entries;
        try {
            fs->ls(pkg.rootPath, &entries);
        } catch (const std::exception &e) {
            MM_WARNING("Failed to list mod package folder at '{}': {}. Skipping mod package '{}'.", pkg.rootPath, e.what(), name);
            continue;
        }
        for (const DirectoryEntry &entry : entries) {
            if (entry.type != FILE_DIRECTORY || isSupportedFolder(entry.name))
                continue;
            pkg.unsupportedFolders.push_back(entry.name);
            MM_WARNING("Unsupported folder '{}' in mod package '{}'. Its contents are ignored.", entry.name, name);
        }

        result.push_back(std::move(pkg));
    }

    return result;
}
