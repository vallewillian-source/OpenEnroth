# Hooks

A hook is a point where the engine calls into mod code or where the engine treats mod configuration specially. Engine code never includes headers from `Mods/`. Hooks are owned by the engine and implemented under `src/Mods/`.

Every PR that adds or changes a hook updates this file in the same PR.

Line numbers are from 2026-12-31 and will move. Function names are the stable reference.

## BitmapOverride: world textures

| Item | Value |
|---|---|
| Interface | `src/Engine/ModHooks/BitmapOverride.h`, `BitmapOverride::loadBitmap()` |
| Engine call site | `ResourceManager::setBitmapOverride()` in `src/Engine/Resources/ResourceManager.h` (line 42) and `ResourceManager::bitmap()` in `src/Engine/Resources/ResourceManager.cpp` (lines 163-176) |
| Owner | Engine resources |
| Implementation | `AssetPackBitmaps` in `src/Mods/AssetPacks/AssetPackBitmaps.cpp`, created by `ModSystem` |
| Installed by | `GameStarter::initialize()` in `src/Application/Startup/GameStarter.cpp`, before `Engine::Initialize()` |
| Tests | `src/Mods/AssetPacks/Tests/AssetPackBitmaps_ut.cpp`, `src/Mods/Tests/ModSystem_ut.cpp` and the `ModTest` suite |

Contract:

- `name` is the `bitmaps.lod` entry in lower case.
- `size` is the size of the original bitmap.
- The return is an image of the same size, or an empty image to keep the original.
- `ResourceManager::bitmap()` calls the hook only after reading the original succeeded. It asserts that a returned image has the original size, applies the same `desaturate()` color adjustment and returns it.
- `bitmapSize()`, `rawBitmap()` and `generated()` are not hooked. Sprites, icons and other LOD entries do not pass through this hook.

## Mods config exclusion: traces

| Item | Value |
|---|---|
| Engine call site | `shouldSkip()` in `src/Engine/Components/Trace/EngineTraceStateAccessor.cpp` (line 23) |
| Owner | Engine trace |
| Mod side | Section name `mods`, registered by `src/Mods/ModConfig.h` |
| Tests | `src/Mods/Tests/ModConfig_ut.cpp` and the `ModTest` trace test |

`shouldSkip()` returns true for sections named `mods`. Recording skips the section and playback does not reset it. Recorded traces only store options outside their defaults, and playback expects the sections in the patch to exist, so a mod option in a trace would break upstream playback. All mod options stay in `[mods]` or in another section skipped here.

## Adding a hook

1. Define the narrowest interface that covers the engine call site in `src/Engine/ModHooks/`.
2. Call it from the engine at the single place that owns the behavior. The engine holds a pointer that is null when mods are off.
3. Implement it under `src/Mods/`, expose it through `ModSystem` and install it only from `GameStarter`.
4. Add or update the tests and the row in this file in the same PR.

The planned hooks for HD textures, 3D models, VR and Lua are in [roadmap.md](roadmap.md).
