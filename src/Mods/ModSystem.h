#pragma once

#include <memory>
#include <vector>

#include "ModConfig.h"
#include "ModPackage.h"

class AssetPackBitmaps;
class BitmapOverride;
class Campaign1567Rules;
class CampaignRules;
class Config;
class FileSystem;
class GroundDetailPackages;
class GroundDetailSource;
class HudSkinPackages;
class HudSkinSource;
class MenuSkinPackages;
class MenuSkinSource;
class ModelPackages;
class StaticModelSource;

/**
 * Entry point that the game uses to load mod packages and install their hooks.
 *
 * Constructing it registers the `[mods]` config section. Calling `load` after the config was read loads the enabled
 * modules, and keeps the hooks they provide alive until this object is destroyed.
 */
class ModSystem {
 public:
    /**
     * @param config                    Game config to register the `[mods]` section in.
     */
    explicit ModSystem(Config *config);
    ~ModSystem();

    /**
     * Loads the packages configured in the `[mods]` section from the `mods` folder of `fs`.
     *
     * With all modules disabled this only clears the previous state, without reading anything from `fs`. Any
     * previous load result is replaced.
     *
     * @param fs                        File system that holds the `mods` folder. Must outlive this object.
     */
    void load(const FileSystem *fs);

    /**
     * @return                          Packages loaded by the last `load` call, in load order.
     */
    [[nodiscard]] const std::vector<ModPackage> &packages() const;

    /**
     * @return                          Hook that replaces world bitmaps, or null when there is nothing to replace.
     */
    [[nodiscard]] BitmapOverride *bitmapOverride() const;

    /**
     * @return                          Hook that supplies static models, or null when no package lists any model.
     */
    [[nodiscard]] StaticModelSource *staticModelSource() const;

    /**
     * @return                          Hook that supplies ground detail when `[mods] ground_detail` is on, or null when
     *                                  no package provides it.
     */
    [[nodiscard]] GroundDetailSource *groundDetailSource() const;

    /**
     * @return                          Hook that supplies HUD panel frames when `[mods] hud_skin` is on, or null when it is off.
     */
    [[nodiscard]] HudSkinSource *hudSkinSource() const;

    /**
     * @return                          Hook that supplies main menu images when packages are loaded, or null when no
     *                                  package module is enabled.
     */
    [[nodiscard]] MenuSkinSource *menuSkinSource() const;

    /**
     * @return                          Campaign profile when `[mods] campaign_1567` is on, or null for MM7 behavior.
     */
    [[nodiscard]] const CampaignRules *campaignRules() const;

 private:
    ModConfig _config;
    std::vector<ModPackage> _packages;
    std::unique_ptr<AssetPackBitmaps> _assetPackBitmaps;
    std::unique_ptr<Campaign1567Rules> _campaign1567;
    std::unique_ptr<GroundDetailPackages> _groundDetail;
    std::unique_ptr<HudSkinPackages> _hudSkin;
    std::unique_ptr<MenuSkinPackages> _menuSkin;
    std::unique_ptr<ModelPackages> _modelPackages;
};
