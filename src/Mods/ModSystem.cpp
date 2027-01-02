#include "ModSystem.h"

#include <memory>
#include <utility>
#include <vector>

#include "Mods/AssetPacks/AssetPackBitmaps.h"
#include "Mods/Campaign1567/Campaign1567Rules.h"
#include "Mods/GroundDetail/GroundDetailPackages.h"
#include "Mods/HudSkin/HudSkinPackages.h"
#include "Mods/MenuSkin/MenuSkinPackages.h"
#include "Mods/Models/ModelPackages.h"

ModSystem::ModSystem(Config *config) : _config(config) {}

ModSystem::~ModSystem() = default;

void ModSystem::load(const FileSystem *fs) {
    _packages.clear();
    _assetPackBitmaps.reset();
    _campaign1567.reset();
    _groundDetail.reset();
    _hudSkin.reset();
    _menuSkin.reset();
    _modelPackages.reset();

    const bool loadPackages = _config.AssetPacks.value() || _config.StaticModels.value() || _config.HudSkin.value() ||
                              _config.GroundDetail.value();
    if (!loadPackages && !_config.Campaign1567.value())
        return;

    if (loadPackages) {
        _packages = discoverModPackages(fs, parseModPackageList(_config.Packages.value()));
        _menuSkin = std::make_unique<MenuSkinPackages>(fs, _packages);
    }

    if (_config.AssetPacks.value()) {
        auto assetPackBitmaps = std::make_unique<AssetPackBitmaps>(fs, _packages);
        if (!assetPackBitmaps->empty())
            _assetPackBitmaps = std::move(assetPackBitmaps);
    }

    if (_config.Campaign1567.value())
        _campaign1567 = std::make_unique<Campaign1567Rules>();

    if (_config.HudSkin.value())
        _hudSkin = std::make_unique<HudSkinPackages>(fs, _packages);

    if (_config.GroundDetail.value()) {
        auto groundDetail = std::make_unique<GroundDetailPackages>(fs, _packages);
        if (!groundDetail->empty())
            _groundDetail = std::move(groundDetail);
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

GroundDetailSource *ModSystem::groundDetailSource() const {
    return _groundDetail.get();
}

HudSkinSource *ModSystem::hudSkinSource() const {
    return _hudSkin.get();
}

MenuSkinSource *ModSystem::menuSkinSource() const {
    return _menuSkin.get();
}

const CampaignRules *ModSystem::campaignRules() const {
    return _campaign1567.get();
}
