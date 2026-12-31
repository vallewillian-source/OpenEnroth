#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "ModManifest.h"

class FileSystem;

/**
 * A discovered and validated mod package.
 *
 * `folder` is the package folder name, always equal to `manifest.id`. `rootPath` is the
 * package folder as a path inside the file system the package was discovered in.
 * `unsupportedFolders` lists subfolder names that no module reads yet. Their contents are
 * never touched and each one produced a log warning during discovery.
 */
struct ModPackage {
    ModManifest manifest;
    std::string folder;
    std::string rootPath;
    std::vector<std::string> unsupportedFolders;
};

/**
 * Parses the comma separated `packages` config value into package folder names.
 *
 * Entries are trimmed of surrounding whitespace, empty entries are dropped and repeated
 * names keep only their first occurrence. Order is preserved. Entries are returned as
 * written, path traversal included. Rejecting them is discovery work, where the warning
 * can name the offending entry.
 *
 * @param list                          Comma separated package names, possibly empty.
 * @return                              Package folder names in load order.
 */
std::vector<std::string> parseModPackageList(std::string_view list);

/**
 * Discovers mod packages in the `mods` folder of the given file system.
 *
 * Only the listed packages are considered. A package that is missing, unreadable or has an
 * invalid manifest is skipped with a log warning and never fails the whole discovery, so
 * the remaining packages are still returned in list order. Entries that are not plain
 * folder names, such as `../x`, are likewise skipped with a warning.
 *
 * @param fs                            File system holding the `mods` folder.
 * @param packages                      Package folder names in load order.
 * @return                              Valid packages in load order.
 */
std::vector<ModPackage> discoverModPackages(const FileSystem *fs, const std::vector<std::string> &packages);
