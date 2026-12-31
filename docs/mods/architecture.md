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

- `engine_mod_hooks` in `src/Engine/ModHooks/CMakeLists.txt` is an interface target that depends only on `library_image` and `library_geometry`.
- `mods` in `src/Mods/CMakeLists.txt` depends on `utility`, `library_config`, `library_json`, `library_filesystem_interface`, `library_logger`, `engine_mod_hooks` and `mods_assetpacks`. It does not depend on the engine target, so `src/Mods` compiles and is tested in `OpenEnroth_UnitTest` without the full engine.
- A future module that needs the engine, such as `Models` or `VR`, can depend on it without creating a cycle between targets.

## Contracts

From `src/Engine/ModHooks/BitmapOverride.h` and `src/Mods/ModSystem.h`:

```cpp
class BitmapOverride {
 public:
    virtual ~BitmapOverride() = default;

    // name: bitmaps.lod entry in lower case. size: size of the original bitmap.
    // Returns an image of the same size, or an empty image to keep the original.
    virtual RgbaImage loadBitmap(std::string_view name, Sizei size) = 0;
};

class ModSystem {
 public:
    explicit ModSystem(Config *config);        // Registers [mods].
    ~ModSystem();

    void load(const FileSystem *fs);           // fs must outlive the ModSystem.
    const std::vector<ModPackage> &packages() const;
    BitmapOverride *bitmapOverride() const;    // Null when there is nothing to replace.
};
```

## Load flow

1. `GameStarter::initialize()` creates `GameConfig` and then `ModSystem`. The `[mods]` section must be registered before `openenroth.ini` is read.
2. `openenroth.ini` is read and the logger starts.
3. `ModSystem::load(ufs)` keeps the file system pointer. When a module is enabled it reads and validates every package in `packages` and builds the file index. No PNG is decoded here.
4. The engine is created. `GameStarter` installs the hook with `resources()->setBitmapOverride(...)` before `Engine::Initialize()`.
5. When the game requests a texture, `ResourceManager::bitmap()` reads the original first, passes its lower-case name and size to the hook and uses the PNG if it fits. It then applies saturation and lightness.
6. On shutdown, the engine is destroyed before `ModSystem`, and `ModSystem` before the configuration and the file system.

Step 5 reads the original first on purpose. It preserves the current behavior for missing textures and provides the expected size. `ResourceManager::bitmap()` asserts `replacement.size() == image.image.size()` after the hook returns a non-empty image. `AssetPackBitmaps` checks the size before returning and rejects mismatches with one warning.

## Lifetime

`GameStarter` declares `_modSystem` right after `_config` in `src/Application/Startup/GameStarter.h`. Its destructor resets the engine and the other systems before member destruction starts. `_modSystem` is then destroyed before `_config` and the file system resources it uses. The engine holds a non-owning pointer to the hook, and `ModSystem` owns the `AssetPackBitmaps` object while that pointer can be used.

## Isolation

- **Traces:** `EngineTraceStateAccessor::shouldSkip()` in `src/Engine/Components/Trace/EngineTraceStateAccessor.cpp` skips sections named `mods`. Recorded traces only store options that differ from defaults, and playback throws when a section in the recorded patch does not exist. Skipping `[mods]` keeps mod options out of traces and prevents playback from resetting them. Traces remain compatible in both directions.
- **Saves and snapshots:** The save format is untouched. No mod data is written, so a save made with mods opens without mods.
- **Existing game tests:** They use in-memory user data and wipe it between tests, so a mod installed on the machine is invisible to them. The `ModTest` suite starts the real `GameStarter` with a temporary user folder and a package.
- **File system during trace playback:** Playback swaps the global `ufs` for an in-memory file system. Package discovery receives a `const FileSystem *` and never reads the global `ufs`.
- **Configuration:** `[mods]` is registered by `ModSystem` through `ModConfig`, without editing `GameConfig.h`. An upstream binary ignores the unknown section when reading `openenroth.ini` but removes it when saving the file on exit.
- **Game data:** Only MM7 data was verified. MM6 and MM8 are not checked.
