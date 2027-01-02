#pragma once

#include <string>

#include "Library/Config/ConfigSection.h"
#include "Library/Config/ConfigEntry.h"

/**
 * The `[mods]` config section.
 *
 * Registered by whoever owns the `Config` the game is started with. Nothing in `src/Mods`
 * reads the game config itself, so this section is all the mods need from it.
 */
class ModConfig : public ConfigSection {
 public:
    explicit ModConfig(Config *config) : ConfigSection(config, "mods") {}

    ConfigEntry<bool> AssetPacks = {this, "asset_packs", false,
        "Enable the asset packs module, which replaces world textures with PNG files from mod packages. "
        "Changes take effect after restarting the game."};

    ConfigEntry<bool> StaticModels = {this, "static_models", false,
        "Enable the static models module, which draws 3D models listed in models.json on outdoor maps and makes them "
        "solid for the party. Changes take effect after restarting the game."};

    ConfigEntry<bool> HudSkin = {this, "hud_skin", false,
        "Enable the HUD skin module, which loads the fullscreen HUD panel frames from the hud folder of mod packages. "
        "When true, the listed packages are read even if the other modules are off. "
        "Changes take effect after restarting the game."};

    ConfigEntry<bool> GroundDetail = {this, "ground_detail", false,
        "Enable the ground detail module, which draws splatted PBR ground and ground decals from chao.json of mod "
        "packages on outdoor maps. Changes take effect after restarting the game."};

    ConfigEntry<std::string> Packages = {this, "packages", "",
        "Comma separated list of mod package folder names to load from the mods folder, in load order. "
        "Only the listed packages are loaded. Changes take effect after restarting the game."};

    ConfigEntry<bool> Campaign1567 = {this, "campaign_1567", false,
        "Enable the 1567 campaign profile, which uses a five-member party and marks campaign saves. "
        "Changes take effect after restarting the game."};
};
