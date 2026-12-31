#include <string>
#include <string_view>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/FileSystem/Memory/MemoryFileSystem.h"
#include "Library/Logger/Logger.h"
#include "Library/Logger/LogSink.h"
#include "Mods/ModPackage.h"
#include "Utility/Memory/Blob.h"

// Log sink that records warning messages so tests can check what discovery reported.
class CapturingLogSink : public LogSink {
 public:
    virtual void write(const LogCategory &, LogLevel level, std::string_view message) override {
        if (level == LOG_WARNING)
            warnings.emplace_back(message);
    }

    std::vector<std::string> warnings;
};

static std::string manifestFor(std::string_view id) {
    return std::string(R"({"format": 1, "id": ")") + std::string(id) + R"(", "name": "Test mod", "version": "1.0"})";
}

static void writePackage(MemoryFileSystem *fs, std::string_view id) {
    fs->write("mods/" + std::string(id) + "/mod.json", Blob::fromString(manifestFor(id)));
}

UNIT_TEST(ModPackageList, Parsing) {
    EXPECT_TRUE(parseModPackageList("").empty());
    EXPECT_TRUE(parseModPackageList("   ").empty());
    EXPECT_TRUE(parseModPackageList(", ,").empty());
    EXPECT_EQ(parseModPackageList("alpha"), std::vector<std::string>({"alpha"}));
    EXPECT_EQ(parseModPackageList(" alpha ,beta ,  gamma "), std::vector<std::string>({"alpha", "beta", "gamma"}));
    EXPECT_EQ(parseModPackageList("alpha,alpha,beta,alpha"), std::vector<std::string>({"alpha", "beta"}));
    EXPECT_EQ(parseModPackageList("alpha,,beta"), std::vector<std::string>({"alpha", "beta"}));
}

UNIT_TEST(ModPackage, DiscoversListedPackagesInOrder) {
    CapturingLogSink sink;
    Logger logger(LOG_TRACE, &sink);

    MemoryFileSystem fs("ram");
    writePackage(&fs, "alpha");
    writePackage(&fs, "beta");
    fs.write("mods/beta/bitmaps/stone.png", Blob::fromString("png"));

    std::vector<ModPackage> packages = discoverModPackages(&fs, {"beta", "alpha"});
    ASSERT_EQ(packages.size(), 2);
    EXPECT_EQ(packages[0].folder, "beta");
    EXPECT_EQ(packages[0].manifest.id, "beta");
    EXPECT_EQ(packages[0].rootPath, "mods/beta");
    EXPECT_EQ(packages[1].folder, "alpha");

    // A package that exists on disk but is not listed is not loaded.
    writePackage(&fs, "unlisted");
    EXPECT_EQ(discoverModPackages(&fs, {"alpha"}).size(), 1);
}

UNIT_TEST(ModPackage, EmptyListDiscoversNothing) {
    MemoryFileSystem fs("ram");
    writePackage(&fs, "alpha");
    EXPECT_TRUE(discoverModPackages(&fs, {}).empty());
    EXPECT_TRUE(discoverModPackages(nullptr, {"alpha"}).empty());
}

UNIT_TEST(ModPackage, MissingPackageInMiddleDoesNotStopOthers) {
    CapturingLogSink sink;
    Logger logger(LOG_TRACE, &sink);

    MemoryFileSystem fs("ram");
    writePackage(&fs, "alpha");
    writePackage(&fs, "gamma");

    std::vector<ModPackage> packages = discoverModPackages(&fs, {"alpha", "missing", "gamma"});
    ASSERT_EQ(packages.size(), 2);
    EXPECT_EQ(packages[0].folder, "alpha");
    EXPECT_EQ(packages[1].folder, "gamma");
    ASSERT_EQ(sink.warnings.size(), 1);
    EXPECT_THAT(sink.warnings[0], testing::HasSubstr("missing"));
}

UNIT_TEST(ModPackage, RepeatedNameLoadsOnce) {
    CapturingLogSink sink;
    Logger logger(LOG_TRACE, &sink);

    MemoryFileSystem fs("ram");
    writePackage(&fs, "alpha");
    EXPECT_EQ(discoverModPackages(&fs, {"alpha", "alpha"}).size(), 1);
}

UNIT_TEST(ModPackage, TraversalNameIsSkipped) {
    CapturingLogSink sink;
    Logger logger(LOG_TRACE, &sink);

    MemoryFileSystem fs("ram");
    // Joining this naively would resolve mods/../outside to outside.
    fs.write("outside/mod.json", Blob::fromString(manifestFor("outside")));
    writePackage(&fs, "alpha");

    std::vector<ModPackage> packages = discoverModPackages(&fs, {"../outside", "alpha"});
    ASSERT_EQ(packages.size(), 1);
    EXPECT_EQ(packages[0].folder, "alpha");
    ASSERT_FALSE(sink.warnings.empty());
    EXPECT_THAT(sink.warnings[0], testing::HasSubstr("../outside"));
}

UNIT_TEST(ModPackage, InvalidManifestIsSkipped) {
    CapturingLogSink sink;
    Logger logger(LOG_TRACE, &sink);

    MemoryFileSystem fs("ram");
    fs.write("mods/broken/mod.json", Blob::fromString("{broken json"));
    writePackage(&fs, "alpha");

    std::vector<ModPackage> packages = discoverModPackages(&fs, {"broken", "alpha"});
    ASSERT_EQ(packages.size(), 1);
    EXPECT_EQ(packages[0].folder, "alpha");
    ASSERT_EQ(sink.warnings.size(), 1);
    EXPECT_THAT(sink.warnings[0], testing::HasSubstr("mods/broken/mod.json"));
}

UNIT_TEST(ModPackage, UnsupportedFolderWarnsButPackageLoads) {
    CapturingLogSink sink;
    Logger logger(LOG_TRACE, &sink);

    MemoryFileSystem fs("ram");
    writePackage(&fs, "alpha");
    fs.write("mods/alpha/bitmaps/stone.png", Blob::fromString("png"));
    fs.write("mods/alpha/sprites/hero.png", Blob::fromString("png"));
    fs.write("mods/alpha/icons/hero.png", Blob::fromString("png"));

    std::vector<ModPackage> packages = discoverModPackages(&fs, {"alpha"});
    ASSERT_EQ(packages.size(), 1);
    EXPECT_THAT(packages[0].unsupportedFolders, testing::UnorderedElementsAre("sprites", "icons"));

    bool warnedAboutSprites = false;
    bool warnedAboutIcons = false;
    for (const std::string &warning : sink.warnings) {
        warnedAboutSprites = warnedAboutSprites || warning.find("sprites") != std::string::npos;
        warnedAboutIcons = warnedAboutIcons || warning.find("icons") != std::string::npos;
    }
    EXPECT_TRUE(warnedAboutSprites);
    EXPECT_TRUE(warnedAboutIcons);
}
