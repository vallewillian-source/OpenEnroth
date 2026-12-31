#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "Testing/Unit/UnitTest.h"

#include "Engine/ModHooks/BitmapOverride.h"
#include "Library/Config/Config.h"
#include "Library/FileSystem/Interface/FileSystem.h"
#include "Library/FileSystem/Memory/MemoryFileSystem.h"
#include "Library/FileSystem/Proxy/ProxyFileSystem.h"
#include "Library/Image/Png.h"
#include "Library/Logger/Logger.h"
#include "Library/Logger/LogSink.h"
#include "Mods/ModSystem.h"
#include "Utility/Memory/Blob.h"
#include "Utility/Streams/MemoryInputStream.h"

namespace {

// File system that counts every call it forwards to its base.
class CountingFileSystem : public ProxyFileSystem {
 public:
    explicit CountingFileSystem(FileSystem *base) : ProxyFileSystem(base) {}

    mutable int calls = 0;

 private:
    virtual bool _exists(NormalPathView path) const noexcept override {
        calls++;
        return ProxyFileSystem::_exists(path);
    }

    virtual FileStat _stat(NormalPathView path) const noexcept override {
        calls++;
        return ProxyFileSystem::_stat(path);
    }

    virtual void _ls(NormalPathView path, std::vector<DirectoryEntry> *entries) const override {
        calls++;
        ProxyFileSystem::_ls(path, entries);
    }

    virtual Blob _read(NormalPathView path) const override {
        calls++;
        return ProxyFileSystem::_read(path);
    }

    virtual void _write(NormalPathView path, const Blob &data) override {
        calls++;
        ProxyFileSystem::_write(path, data);
    }

    virtual std::unique_ptr<InputStream> _openForReading(NormalPathView path) const override {
        calls++;
        return ProxyFileSystem::_openForReading(path);
    }

    virtual std::unique_ptr<OutputStream> _openForWriting(NormalPathView path) override {
        calls++;
        return ProxyFileSystem::_openForWriting(path);
    }

    virtual bool _remove(NormalPathView path) override {
        calls++;
        return ProxyFileSystem::_remove(path);
    }

    virtual std::string _displayPath(NormalPathView path) const noexcept override {
        calls++;
        return ProxyFileSystem::_displayPath(path);
    }
};

} // namespace

static void writePackage(MemoryFileSystem *fs, std::string_view id) {
    const std::string manifest =
        std::string(R"({"format": 1, "id": ")") + std::string(id) + R"(", "name": "Test mod", "version": "1.0"})";
    fs->write("mods/" + std::string(id) + "/mod.json", Blob::fromString(manifest));
}

static void loadModsConfig(Config *config, bool assetPacks, std::string_view packages) {
    const std::string ini = std::string("[mods]\nasset_packs = ") + (assetPacks ? "true" : "false") +
        "\npackages = " + std::string(packages) + "\n";
    MemoryInputStream stream(ini.data(), ini.size());
    config->load(&stream);
}

UNIT_TEST(ModSystem, DisabledModuleDoesNotReadModsFolder) {
    MemoryFileSystem fs("ram");
    writePackage(&fs, "alpha");
    fs.write("mods/alpha/bitmaps/stone.png", png::encode(RgbaImage::solid(Color(10, 20, 30), 4, 4)));

    Config config;
    ModSystem system(&config);
    loadModsConfig(&config, false, "alpha");

    CountingFileSystem countingFs(&fs);
    system.load(&countingFs);

    EXPECT_EQ(system.bitmapOverride(), nullptr);
    EXPECT_TRUE(system.packages().empty());
    EXPECT_EQ(countingFs.calls, 0);
}

UNIT_TEST(ModSystem, EnabledModuleLoadsPackagesAndOverride) {
    MemoryFileSystem fs("ram");
    writePackage(&fs, "alpha");
    RgbaImage expected = RgbaImage::solid(Color(10, 20, 30), 4, 4);
    fs.write("mods/alpha/bitmaps/stone.png", png::encode(expected));

    Config config;
    ModSystem system(&config);
    loadModsConfig(&config, true, "alpha");
    system.load(&fs);

    ASSERT_EQ(system.packages().size(), 1);
    EXPECT_EQ(system.packages()[0].folder, "alpha");
    ASSERT_NE(system.bitmapOverride(), nullptr);

    RgbaImage result = system.bitmapOverride()->loadBitmap("stone", Sizei(4, 4));
    ASSERT_TRUE(result);
    EXPECT_EQ(result, expected);
}

UNIT_TEST(ModSystem, EnabledModuleWithoutBitmapsHasNoOverride) {
    MemoryFileSystem fs("ram");
    writePackage(&fs, "alpha");

    Config config;
    ModSystem system(&config);
    loadModsConfig(&config, true, "alpha");
    system.load(&fs);

    ASSERT_EQ(system.packages().size(), 1);
    EXPECT_EQ(system.bitmapOverride(), nullptr);
}

UNIT_TEST(ModSystem, EnabledModuleWithoutPackagesDoesNotReadModsFolder) {
    MemoryFileSystem fs("ram");
    writePackage(&fs, "alpha");

    Config config;
    ModSystem system(&config);
    loadModsConfig(&config, true, "");

    CountingFileSystem countingFs(&fs);
    system.load(&countingFs);

    EXPECT_EQ(system.bitmapOverride(), nullptr);
    EXPECT_TRUE(system.packages().empty());
    EXPECT_EQ(countingFs.calls, 0);
}
