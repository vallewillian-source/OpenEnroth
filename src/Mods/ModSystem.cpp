#include "ModSystem.h"

#include <memory>
#include <utility>
#include <vector>

#include "Mods/AssetPacks/AssetPackBitmaps.h"
#include "Mods/Models/ModelPackages.h"

ModSystem::ModSystem(Config *config) : _config(config) {}

ModSystem::~ModSystem() = default;

void ModSystem::load(const FileSystem *fs) {
    _packages.clear();
    _assetPackBitmaps.reset();
    _modelPackages.reset();

    if (!_config.AssetPacks.value() && !_config.StaticModels.value())
        return;

    _packages = discoverModPackages(fs, parseModPackageList(_config.Packages.value()));

    if (_config.AssetPacks.value()) {
        auto assetPackBitmaps = std::make_unique<AssetPackBitmaps>(fs, _packages);
        if (!assetPackBitmaps->empty())
            _assetPackBitmaps = std::move(assetPackBitmaps);
    }

    if (_config.StaticModels.value()) {
        auto modelPackages = std::make_unique<ModelPackages>(fs, _packages);
        if (!modelPackages->empty())
            _modelPackages = std::move(modelPackages);
    }
}

const std::vector<ModPackage> &ModSystem::packages() const {
    return _packages;
}

BitmapOverride *ModSystem::bitmapOverride() const {
    return _assetPackBitmaps.get();
}

StaticModelSource *ModSystem::staticModelSource() const {
    return _modelPackages.get();
}
