#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Library/FileSystem/Memory/MemoryFileSystem.h"
#include "Library/Image/Png.h"
#include "Library/Logger/Logger.h"
#include "Library/Logger/LogSink.h"
#include "Mods/AssetPacks/AssetPackBitmaps.h"
#include "Mods/ModPackage.h"
#include "Utility/Memory/Blob.h"

namespace {

// Log sink that records warning messages so tests can check what the asset packs reported.
class WarningSink : public LogSink {
 public:
    virtual void write(const LogCategory &, LogLevel level, std::string_view message) override {
        if (level == LOG_WARNING)
            warnings.emplace_back(message);
    }

    std::vector<std::string> warnings;
};

} // namespace

static ModPackage makePackage(std::string folder) {
    ModPackage package;
    package.folder = std::move(folder);
    package.rootPath = "mods/" + package.folder;
    return package;
}

static void writeBitmap(MemoryFileSystem *fs, std::string_view path, Color color, Sizei size) {
    fs->write(path, png::encode(RgbaImage::solid(color, size)));
}

UNIT_TEST(AssetPackBitmaps, ReplacesBitmapWithSameSize) {
    WarningSink sink;
    Logger logger(LOG_TRACE, &sink);

    MemoryFileSystem fs("ram");
    RgbaImage expected = RgbaImage::solid(Color(10, 20, 30), 4, 4);
    fs.write("mods/alpha/bitmaps/hhm3ch.png", png::encode(expected));

    AssetPackBitmaps bitmaps(&fs, {makePackage("alpha")});
    ASSERT_FALSE(bitmaps.empty());

    RgbaImage result = bitmaps.loadBitmap("hhm3ch", Sizei(4, 4));
    ASSERT_TRUE(result);
    EXPECT_EQ(result, expected);
    EXPECT_TRUE(sink.warnings.empty());
}

UNIT_TEST(AssetPackBitmaps, WrongSizeIsRejectedAndWarnedOnce) {
    WarningSink sink;
    Logger logger(LOG_TRACE, &sink);

    MemoryFileSystem fs("ram");
    writeBitmap(&fs, "mods/alpha/bitmaps/stone.png", Color(10, 20, 30), Sizei(8, 8));

    AssetPackBitmaps bitmaps(&fs, {makePackage("alpha")});
    EXPECT_FALSE(bitmaps.loadBitmap("stone", Sizei(4, 4)));
    ASSERT_EQ(sink.warnings.size(), 1);
    EXPECT_THAT(sink.warnings[0], testing::HasSubstr("alpha"));
    EXPECT_THAT(sink.warnings[0], testing::HasSubstr("stone.png"));
    EXPECT_THAT(sink.warnings[0], testing::HasSubstr("4x4"));
    EXPECT_THAT(sink.warnings[0], testing::HasSubstr("8x8"));

    // The rejected entry left the index, so the next call returns without warning again.
    EXPECT_FALSE(bitmaps.loadBitmap("stone", Sizei(4, 4)));
    EXPECT_EQ(sink.warnings.size(), 1);
}

UNIT_TEST(AssetPackBitmaps, CorruptPngIsRejectedAndWarnedOnce) {
    WarningSink sink;
    Logger logger(LOG_TRACE, &sink);

    MemoryFileSystem fs("ram");
    fs.write("mods/alpha/bitmaps/stone.png", Blob::fromString("not a png"));

    AssetPackBitmaps bitmaps(&fs, {makePackage("alpha")});
    EXPECT_TRUE(sink.warnings.empty());
    EXPECT_FALSE(bitmaps.loadBitmap("stone", Sizei(4, 4)));
    ASSERT_EQ(sink.warnings.size(), 1);
    EXPECT_THAT(sink.warnings[0], testing::HasSubstr("alpha"));
    EXPECT_THAT(sink.warnings[0], testing::HasSubstr("stone.png"));
    EXPECT_THAT(sink.warnings[0], testing::HasSubstr("4x4"));

    EXPECT_FALSE(bitmaps.loadBitmap("stone", Sizei(4, 4)));
    EXPECT_EQ(sink.warnings.size(), 1);
}

UNIT_TEST(AssetPackBitmaps, NamesAreCaseInsensitive) {
    WarningSink sink;
    Logger logger(LOG_TRACE, &sink);

    MemoryFileSystem fs("ram");
    RgbaImage expected = RgbaImage::solid(Color(10, 20, 30), 4, 4);
    fs.write("mods/alpha/bitmaps/HHM3CH.PNG", png::encode(expected));

    AssetPackBitmaps bitmaps(&fs, {makePackage("alpha")});
    for (std::string_view query : {"hhm3ch", "HHM3CH", "Hhm3Ch"}) {
        RgbaImage result = bitmaps.loadBitmap(query, Sizei(4, 4));
        ASSERT_TRUE(result) << query;
        EXPECT_EQ(result, expected) << query;
    }
    EXPECT_TRUE(sink.warnings.empty());
}

UNIT_TEST(AssetPackBitmaps, MissingNameReturnsEmpty) {
    WarningSink sink;
    Logger logger(LOG_TRACE, &sink);

    MemoryFileSystem fs("ram");
    writeBitmap(&fs, "mods/alpha/bitmaps/stone.png", Color(10, 20, 30), Sizei(4, 4));

    AssetPackBitmaps bitmaps(&fs, {makePackage("alpha")});
    EXPECT_FALSE(bitmaps.loadBitmap("missing", Sizei(4, 4)));
    EXPECT_TRUE(sink.warnings.empty());
}

UNIT_TEST(AssetPackBitmaps, LastPackageWins) {
    WarningSink sink;
    Logger logger(LOG_TRACE, &sink);

    MemoryFileSystem fs("ram");
    RgbaImage red = RgbaImage::solid(Color(255, 0, 0), 4, 4);
    RgbaImage blue = RgbaImage::solid(Color(0, 0, 255), 4, 4);
    fs.write("mods/alpha/bitmaps/stone.png", png::encode(red));
    fs.write("mods/beta/bitmaps/stone.png", png::encode(blue));

    {
        AssetPackBitmaps bitmaps(&fs, {makePackage("alpha"), makePackage("beta")});
        RgbaImage result = bitmaps.loadBitmap("stone", Sizei(4, 4));
        ASSERT_TRUE(result);
        EXPECT_EQ(result, blue);
    }
    ASSERT_EQ(sink.warnings.size(), 1);
    EXPECT_THAT(sink.warnings[0], testing::HasSubstr("alpha"));
    EXPECT_THAT(sink.warnings[0], testing::HasSubstr("beta"));

    sink.warnings.clear();
    AssetPackBitmaps reversed(&fs, {makePackage("beta"), makePackage("alpha")});
    RgbaImage result = reversed.loadBitmap("stone", Sizei(4, 4));
    ASSERT_TRUE(result);
    EXPECT_EQ(result, red);
    ASSERT_EQ(sink.warnings.size(), 1);
    EXPECT_THAT(sink.warnings[0], testing::HasSubstr("alpha"));
    EXPECT_THAT(sink.warnings[0], testing::HasSubstr("beta"));
}

UNIT_TEST(AssetPackBitmaps, FilesDifferingOnlyInCaseWarn) {
    WarningSink sink;
    Logger logger(LOG_TRACE, &sink);

    MemoryFileSystem fs("ram");
    RgbaImage first = RgbaImage::solid(Color(10, 20, 30), 4, 4);
    RgbaImage second = RgbaImage::solid(Color(40, 50, 60), 4, 4);
    fs.write("mods/alpha/bitmaps/Stone.png", png::encode(first));
    fs.write("mods/alpha/bitmaps/stone.png", png::encode(second));

    AssetPackBitmaps bitmaps(&fs, {makePackage("alpha")});
    ASSERT_EQ(sink.warnings.size(), 1);
    EXPECT_THAT(sink.warnings[0], testing::HasSubstr("alpha"));
    EXPECT_THAT(sink.warnings[0], testing::HasSubstr("Stone.png"));
    EXPECT_THAT(sink.warnings[0], testing::HasSubstr("stone.png"));

    // Sorted listing makes the bare ASCII order decide which file is indexed.
    RgbaImage result = bitmaps.loadBitmap("stone", Sizei(4, 4));
    ASSERT_TRUE(result);
    EXPECT_EQ(result, first);
}
