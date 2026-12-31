#pragma once

#include <optional>
#include <string>
#include <string_view>

/**
 * Contents of a package `mod.json` manifest.
 *
 * `author` and `license` are optional and stay empty when the manifest does not set them.
 */
struct ModManifest {
    int format = 0;
    std::string id;
    std::string name;
    std::string version;
    std::string author;
    std::string license;

    friend bool operator==(const ModManifest &l, const ModManifest &r) = default;
};

/**
 * Checks whether a string can be a mod package id.
 *
 * A valid id is non-empty and consists only of lowercase letters, digits and hyphens.
 *
 * @param id                            String to check.
 * @return                              Whether `id` is a valid mod package id.
 */
bool isValidModId(std::string_view id);

/**
 * Parses and validates a `mod.json` manifest.
 *
 * Every required field is checked for presence and type, because the project JSON macro
 * silently accepts missing fields. Unknown fields only produce a log warning and do not
 * invalidate the manifest. Only format 1 is accepted, and `id` must match `folderName`
 * when the latter is not empty.
 *
 * @param text                          Manifest file contents.
 * @param folderName                    Name of the folder holding the manifest.
 * @param[out] error                    Set to a human readable failure reason on failure, if not null.
 * @return                              The parsed manifest, or nothing if the manifest is invalid.
 */
std::optional<ModManifest> parseModManifest(std::string_view text, std::string_view folderName, std::string *error = nullptr);
