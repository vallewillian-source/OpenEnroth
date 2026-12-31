#include "ModSystem.h"

#include <memory>
#include <utility>
#include <vector>

#include "Mods/AssetPacks/AssetPackBitmaps.h"

ModSystem::ModSystem(Config *config) : _config(config) {}

ModSystem::~ModSystem() = default;

void ModSystem::load(const FileSystem *fs) {
    _packages.clear();
    _assetPackBitmaps.reset();

    if (!_config.AssetPacks.value())
        return;

    _packages = discoverModPackages(fs, parseModPackageList(_config.Packages.value()));
    auto assetPackBitmaps = std::make_unique<AssetPackBitmaps>(fs, _packages);
    if (!assetPackBitmaps->empty())
        _assetPackBitmaps = std::move(assetPackBitmaps);
}

const std::vector<ModPackage> &ModSystem::packages() const {
    return _packages;
}

BitmapOverride *ModSystem::bitmapOverride() const {
    return _assetPackBitmaps.get();
}
