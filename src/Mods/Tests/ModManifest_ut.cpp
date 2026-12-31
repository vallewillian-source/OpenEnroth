#include <string>
#include <string_view>

#include "Testing/Unit/UnitTest.h"

#include "Mods/ModManifest.h"

static const char *validManifest = R"({
    "format": 1,
    "id": "example-texture",
    "name": "Example texture",
    "version": "1.0.0",
    "author": "OpenEnroth fork",
    "license": "CC0-1.0"
})";

UNIT_TEST(ModManifest, Valid) {
    std::string error;
    auto manifest = parseModManifest(validManifest, "example-texture", &error);
    ASSERT_TRUE(manifest.has_value()) << error;
    EXPECT_EQ(manifest->format, 1);
    EXPECT_EQ(manifest->id, "example-texture");
    EXPECT_EQ(manifest->name, "Example texture");
    EXPECT_EQ(manifest->version, "1.0.0");
    EXPECT_EQ(manifest->author, "OpenEnroth fork");
    EXPECT_EQ(manifest->license, "CC0-1.0");
}

UNIT_TEST(ModManifest, ValidWithoutOptionalFields) {
    auto manifest = parseModManifest(
        R"({"format": 1, "id": "minimal", "name": "Minimal", "version": "0.1"})", "minimal");
    ASSERT_TRUE(manifest.has_value());
    EXPECT_TRUE(manifest->author.empty());
    EXPECT_TRUE(manifest->license.empty());
}

UNIT_TEST(ModManifest, BrokenJson) {
    std::string error;
    EXPECT_FALSE(parseModManifest("{not json", "example-texture", &error).has_value());
    EXPECT_THAT(error, testing::HasSubstr("invalid JSON"));
    EXPECT_FALSE(parseModManifest("", "example-texture").has_value());
    EXPECT_FALSE(parseModManifest("[1, 2, 3]", "example-texture").has_value());
}

UNIT_TEST(ModManifest, MissingRequiredField) {
    // The project JSON macro accepts missing fields silently, so presence has to be checked by hand.
    const std::string_view manifests[] = {
        R"({"id": "example-texture", "name": "Example", "version": "1.0"})",
        R"({"format": 1, "name": "Example", "version": "1.0"})",
        R"({"format": 1, "id": "example-texture", "version": "1.0"})",
        R"({"format": 1, "id": "example-texture", "name": "Example"})",
    };
    for (std::string_view text : manifests) {
        std::string error;
        EXPECT_FALSE(parseModManifest(text, "example-texture", &error).has_value()) << text;
        EXPECT_THAT(error, testing::HasSubstr("missing required field")) << text;
    }
}

UNIT_TEST(ModManifest, EmptyRequiredField) {
    const std::string_view manifests[] = {
        R"({"format": 1, "id": "", "name": "Example", "version": "1.0"})",
        R"({"format": 1, "id": "example-texture", "name": "", "version": "1.0"})",
        R"({"format": 1, "id": "example-texture", "name": "   ", "version": "1.0"})",
        R"({"format": 1, "id": "example-texture", "name": "Example", "version": ""})",
        R"({"format": 1, "id": "example-texture", "name": "Example", "version": "  "})",
    };
    for (std::string_view text : manifests)
        EXPECT_FALSE(parseModManifest(text, "example-texture").has_value()) << text;
}

UNIT_TEST(ModManifest, WrongFieldType) {
    const std::string_view manifests[] = {
        R"({"format": "1", "id": "example-texture", "name": "Example", "version": "1.0"})",
        R"({"format": 1, "id": 5, "name": "Example", "version": "1.0"})",
        R"({"format": 1, "id": "example-texture", "name": 5, "version": "1.0"})",
        R"({"format": 1, "id": "example-texture", "name": "Example", "version": true})",
        R"({"format": 1, "id": "example-texture", "name": "Example", "version": "1.0", "author": 5})",
        R"({"format": 1, "id": "example-texture", "name": "Example", "version": "1.0", "license": [1]})",
    };
    for (std::string_view text : manifests)
        EXPECT_FALSE(parseModManifest(text, "example-texture").has_value()) << text;
}

UNIT_TEST(ModManifest, UnknownFormat) {
    for (std::string_view format : {"0", "2", "-1"}) {
        const std::string text =
            std::string(R"({"format": )") + std::string(format) + R"(, "id": "example-texture", "name": "Example", "version": "1.0"})";
        std::string error;
        EXPECT_FALSE(parseModManifest(text, "example-texture", &error).has_value()) << text;
        EXPECT_THAT(error, testing::HasSubstr("unsupported format")) << text;
    }
}

UNIT_TEST(ModManifest, InvalidId) {
    for (std::string_view id : {"Example", "ex_ample", "ex ample", "ex.ample", "../x", "ex/ample"}) {
        const std::string text =
            std::string(R"({"format": 1, "id": ")") + std::string(id) + R"(", "name": "Example", "version": "1.0"})";
        EXPECT_FALSE(parseModManifest(text, "").has_value()) << id;
    }
    EXPECT_FALSE(isValidModId(""));
    EXPECT_TRUE(isValidModId("a-1-b"));
}

UNIT_TEST(ModManifest, IdDiffersFromFolder) {
    std::string error;
    EXPECT_FALSE(parseModManifest(validManifest, "other-folder", &error).has_value());
    EXPECT_THAT(error, testing::HasSubstr("package folder is"));
}

UNIT_TEST(ModManifest, ExtraFieldStaysValid) {
    auto manifest = parseModManifest(
        R"({"format": 1, "id": "example-texture", "name": "Example", "version": "1.0", "homepage": "https://example.invalid"})",
        "example-texture");
    EXPECT_TRUE(manifest.has_value());
}
