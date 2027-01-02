# Architecture

## Dependency direction

```text
Utility  <-  Library  <-  Engine/ModHooks  <-  Engine
                                ^                ^
                                |                |
                             src/Mods            |
                                ^                |
                                +--- Application/Startup
```

- Interfaces live in `src/Engine/ModHooks/` because the engine calls them, so the engine owns them. The design matches `EngineCallObserver` in `src/Engine/EngineCallObserver.h`.
- Implementations live in `src/Mods/`.
- Only `GameStarter` registers mods. The engine keeps a pointer that is null when mods are off, and no new global variable exists.
- No file outside `src/Mods/`, `src/Application/Startup/` and `test/` includes a header from `Mods/`. Engine code includes only `Engine/ModHooks/*`.

## CMake targets

- `engine_mod_hooks` in `src/Engine/ModHooks/CMakeLists.txt` is an interface target that depends only on `library_image`, `library_geometry` and `utility`.
- `mods` in `src/Mods/CMakeLists.txt` depends on `utility`, `library_config`, `library_json`, `library_filesystem_interface`, `library_logger`, `engine_mod_hooks`, `mods_assetpacks` and `mods_models`. It does not depend on the engine target, so `src/Mods` compiles and is tested in `OpenEnroth_UnitTest` without the full engine.
- `mods_models` in `src/Mods/Models/CMakeLists.txt` holds the restricted GLB reader and the package index for `models.json`. It depends on `library_json`, `library_filesystem_interface`, `library_logger`, `library_image` and `engine_mod_hooks`.
- `mods_grounddetail` in `src/Mods/GroundDetail/CMakeLists.txt` holds the package index for `chao.json` and its PNG blobs. It depends on `library_json`, `library_filesystem_interface`, `library_logger`, `library_geometry` and `engine_mod_hooks`.
- `mods_menuskin` in `src/Mods/MenuSkin/CMakeLists.txt` holds the package index for the main menu images under `menu/`. It depends on `library_image`, `library_filesystem_interface`, `library_logger` and `engine_mod_hooks`.
- A future module that needs the engine, such as `VR`, can depend on it without creating a cycle between targets.

## Contracts

From `src/Engine/ModHooks/BitmapOverride.h`, `src/Engine/ModHooks/StaticModelSource.h` and `src/Mods/ModSystem.h`:

```cpp
class BitmapOverride {
 public:
    virtual ~BitmapOverride() = default;

    // name: bitmaps.lod entry in lower case. size: size of the original bitmap.
    // Returns an image of the same size, or an empty image to keep the original.
    virtual RgbaImage loadBitmap(std::string_view name, Sizei size) = 0;
};

class StaticModelSource {
 public:
    virtual ~StaticModelSource() = default;

    // mapFileName: map table file name, e.g. "out01.odm".
    // Returns models in engine world coordinates, Z up, +X east and +Y north.
    virtual std::vector<StaticModel> modelsForMap(std::string_view mapFileName) = 0;
};

class ModSystem {
 public:
    explicit ModSystem(Config *config);        // Registers [mods].
    ~ModSystem();

    void load(const FileSystem *fs);           // fs must outlive the ModSystem.
    const std::vector<ModPackage> &packages() const;
    BitmapOverride *bitmapOverride() const;    // Null when there is nothing to replace.
    StaticModelSource *staticModelSource() const; // Null when no package lists any model.
    GroundDetailSource *groundDetailSource() const; // Null when no package provides ground detail.
};
```

## Load flow

1. `GameStarter::initialize()` creates `GameConfig` and then `ModSystem`. The `[mods]` section must be registered before `openenroth.ini` is read.
2. `openenroth.ini` is read and the logger starts.
3. `ModSystem::load(ufs)` keeps the file system pointer. When a module is enabled it reads and validates every package in `packages` and builds the file index. `AssetPacks` indexes `bitmaps/` and `Models` reads `models.json`, without decoding any PNG or model here. When packages are loaded, `MenuSkin` also indexes the `menu/` folders without decoding any PNG.
4. The engine is created. `GameStarter` installs the bitmap hook with `resources()->setBitmapOverride(...)` before `Engine::Initialize()`, installs the static model hook on the engine with `Engine::setStaticModelSource(...)` before `Engine::Initialize()`, and on the renderer with `render->setStaticModelSource(...)` after renderer initialization. It installs the ground detail hook on the renderer with `render->setGroundDetailSource(...)` at the same point, and installs the main menu skin hook on the engine with `Engine::setMenuSkinSource(...)` before `Engine::Initialize()`.
5. When the game requests a texture, `ResourceManager::bitmap()` reads the original first, passes its lower-case name and size to the hook and uses the PNG if it fits. It then applies saturation and lightness.
6. When an outdoor map initializes, `OutdoorLocation::Initialize()` asks `Engine::staticModelSource()` for the map models and builds `StaticModelCollision`, a 3D grid of the model triangles used by party collision and floor lookup. The parsed models and their PNG blobs are released once the grid is built.
7. When the game draws an outdoor map, `OutdoorLocation::ExecDraw()` calls `render->DrawStaticModels()` after the buildings. `OpenGLStaticModels` asks `StaticModelSource::modelsForMap()` for the current map once, decodes the PNG images one at a time, uploads one mesh and one texture set per model file with mipmaps and draws every instance with its placement transform. It releases the GPU resources when the map changes and when the shaders reload.
8. In `OpenGLRenderer::DrawOutdoorTerrain()` the renderer asks `GroundDetailSource::groundDetailForMap()` for the current map once, uploads the splat, gravel, material arrays and decal array, builds the projected decal mesh and draws the decals after the terrain. It releases them with the terrain buffers.
9. On shutdown, the engine is destroyed before `ModSystem`, and `ModSystem` before the configuration and the file system.

Step 5 reads the original first on purpose. It preserves the current behavior for missing textures and provides the expected size. `ResourceManager::bitmap()` asserts `replacement.size() == image.image.size()` after the hook returns a non-empty image. `AssetPackBitmaps` checks the size before returning and rejects mismatches with one warning.

## Lifetime

`GameStarter` declares `_modSystem` right after `_config` in `src/Application/Startup/GameStarter.h`. Its destructor resets the engine and the other systems before member destruction starts. `_modSystem` is then destroyed before `_config` and the file system resources it uses. The engine and the renderer hold non-owning pointers to the hooks, and `ModSystem` owns the `AssetPackBitmaps` and `ModelPackages` objects while those pointers can be used.

## Isolation

- **Traces:** `EngineTraceStateAccessor::shouldSkip()` in `src/Engine/Components/Trace/EngineTraceStateAccessor.cpp` skips sections named `mods`. Recorded traces only store options that differ from defaults, and playback throws when a section in the recorded patch does not exist. Skipping `[mods]` keeps mod options out of traces and prevents playback from resetting them.
- **Saves and snapshots:** Mod packages write no save data. The 1567 campaign save entries are described under CampaignRules in [hooks.md](hooks.md).
- **Existing game tests:** They use in-memory user data and wipe it between tests, so a mod installed on the machine is invisible to them. The `ModTest` suite starts the real `GameStarter` with a temporary user folder and a package.
- **File system during trace playback:** Playback swaps the global `ufs` for an in-memory file system. Package discovery receives a `const FileSystem *` and never reads the global `ufs`.
- **Configuration:** `[mods]` is registered by `ModSystem` through `ModConfig`, without editing `GameConfig.h`. Each module option defaults to false, and a module that is off is not loaded or hooked. An upstream binary ignores the unknown section when reading `openenroth.ini` but removes it when saving the file on exit.
- **Invalid model files:** A missing or invalid `models.json`, `.glb` or embedded PNG logs a warning and the affected model is skipped. The game keeps running and the frame is the same as without the model.
- **Game data:** Only 1567 data was verified. MM6 and MM8 are not targets of this fork. The MM7 archive in `~/Games/MM7` stays a read-only source for new assets and animations.
