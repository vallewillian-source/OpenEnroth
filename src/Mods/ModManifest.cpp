#include <array>
#include <cctype>
#include <string>
#include <string_view>
#include <utility>

#include "Library/Json/Json.h"
#include "Library/Logger/Logger.h"

#include "ModManifest.h"

MM_DEFINE_JSON_STRUCT_SERIALIZATION_FUNCTIONS(ModManifest, (
    (format, "format"),
    (id, "id"),
    (name, "name"),
    (version, "version"),
    (author, "author"),
    (license, "license")
))

bool isValidModId(std::string_view id) {
    if (id.empty())
        return false;

    for (char c : id) {
        const bool isDigit = c >= '0' && c <= '9';
        const bool isLower = c >= 'a' && c <= 'z';
        if (!isDigit && !isLower && c != '-')
            return false;
    }
    return true;
}

static std::string_view trimWhitespace(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front())))
        s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back())))
        s.remove_suffix(1);
    return s;
}

static std::optional<ModManifest> failParse(std::string *error, std::string message) {
    if (error)
        *error = std::move(message);
    return std::nullopt;
}

std::optional<ModManifest> parseModManifest(std::string_view text, std::string_view folderName, std::string *error) {
    Json json;
    try {
        json = Json::parse(text.begin(), text.end());
    } catch (const std::exception &e) {
        return failParse(error, std::string("invalid JSON: ") + e.what());
    }

    if (!json.is_object())
        return failParse(error, "manifest root must be a JSON object");

    static constexpr std::array<std::string_view, 6> knownFields = {"format", "id", "name", "version", "author", "license"};
    for (const auto &item : json.items()) {
        bool known = false;
        for (std::string_view field : knownFields)
            known = known || item.key() == field;
        if (!known)
            MM_WARNING("Unknown field '{}' in mod manifest for folder '{}'. The field is ignored.", item.key(), folderName);
    }

    const auto requiredString = [&json, error](std::string_view field, std::string *value) -> bool {
        if (!json.contains(field)) {
            if (error)
                *error = std::string("missing required field '") + std::string(field) + "'";
            return false;
        }
        if (!json[field].is_string()) {
            if (error)
                *error = std::string("field '") + std::string(field) + "' must be a string";
            return false;
        }
        *value = json[field].get<std::string>();
        return true;
    };

    ModManifest manifest;

    if (!json.contains("format"))
        return failParse(error, "missing required field 'format'");
    if (!json["format"].is_number_integer() && !json["format"].is_number_unsigned())
        return failParse(error, "field 'format' must be an integer");
    manifest.format = json["format"].get<int>();
    if (manifest.format != 1)
        return failParse(error, "unsupported format " + std::to_string(manifest.format) + ", only format 1 is supported");

    if (!requiredString("id", &manifest.id))
        return std::nullopt;
    if (!isValidModId(manifest.id))
        return failParse(error, "field 'id' must contain only lowercase letters, digits and hyphens, got '" + manifest.id + "'");
    if (!folderName.empty() && manifest.id != folderName)
        return failParse(error, "field 'id' is '" + manifest.id + "' but the package folder is '" + std::string(folderName) + "'");

    if (!requiredString("name", &manifest.name))
        return std::nullopt;
    if (trimWhitespace(manifest.name).empty())
        return failParse(error, "field 'name' must not be empty");

    if (!requiredString("version", &manifest.version))
        return std::nullopt;
    if (trimWhitespace(manifest.version).empty())
        return failParse(error, "field 'version' must not be empty");

    for (std::string_view field : {std::string_view("author"), std::string_view("license")}) {
        if (!json.contains(field))
            continue;
        if (!json[field].is_string())
            return failParse(error, "field '" + std::string(field) + "' must be a string");
    }
    if (json.contains("author"))
        manifest.author = json["author"].get<std::string>();
    if (json.contains("license"))
        manifest.license = json["license"].get<std::string>();

    return manifest;
}
