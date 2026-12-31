#include <string>
#include <string_view>

#include "Testing/Unit/UnitTest.h"

#include "Library/Config/Config.h"
#include "Library/Logger/Logger.h"
#include "Library/Logger/LogSink.h"
#include "Mods/ModConfig.h"
#include "Utility/Memory/Blob.h"
#include "Utility/Streams/BlobOutputStream.h"
#include "Utility/Streams/MemoryInputStream.h"

namespace {

// Null log sink that discards all messages.
class NullLogSink : public LogSink {
 public:
    virtual void write(const LogCategory &, LogLevel, std::string_view) override {}
};

// Fixture that installs a logger, which Config::load and Config::save rely on.
class ModConfigTest : public testing::Test {
 protected:
    NullLogSink _sink;
    Logger _logger{LOG_TRACE, &_sink};
};

// A Config owning just the mods section, the way the game config will own it.
struct ModTestConfig : Config {
    ModTestConfig() : mods(this) {}

    ModConfig mods;
};

} // namespace

UNIT_TEST_FIXTURE(ModConfigTest, DefaultsAreOffAndEmpty) {
    ModTestConfig config;
    EXPECT_EQ(config.mods.name(), "mods");
    EXPECT_FALSE(config.mods.AssetPacks.value());
    EXPECT_TRUE(config.mods.Packages.value().empty());
}

UNIT_TEST_FIXTURE(ModConfigTest, LoadsFromIni) {
    ModTestConfig config;

    std::string_view ini = "[mods]\nasset_packs = true\npackages = alpha, beta\n";
    MemoryInputStream stream(ini.data(), ini.size());
    EXPECT_NO_THROW(config.load(&stream));
    EXPECT_TRUE(config.mods.AssetPacks.value());
    EXPECT_EQ(config.mods.Packages.value(), "alpha, beta");
}

UNIT_TEST_FIXTURE(ModConfigTest, SavesToIniAndLoadsBack) {
    ModTestConfig config;
    config.mods.AssetPacks.setValue(true);
    config.mods.Packages.setValue("alpha,beta");

    Blob blob;
    {
        BlobOutputStream stream(&blob);
        EXPECT_NO_THROW(config.save(&stream));
    }

    const std::string saved(blob.str());
    EXPECT_THAT(saved, testing::HasSubstr("[mods]"));
    EXPECT_THAT(saved, testing::HasSubstr("asset_packs"));
    EXPECT_THAT(saved, testing::HasSubstr("packages"));

    ModTestConfig reloaded;
    MemoryInputStream stream(blob.data(), blob.size());
    EXPECT_NO_THROW(reloaded.load(&stream));
    EXPECT_TRUE(reloaded.mods.AssetPacks.value());
    EXPECT_EQ(reloaded.mods.Packages.value(), "alpha,beta");
}
