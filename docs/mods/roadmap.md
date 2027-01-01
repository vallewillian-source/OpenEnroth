# Roadmap

This page records the technical path for the next mods and the engine traps already found in the code. It covers what the current foundation does not do yet.

The current delivery replaces world bitmaps with images of the same size and draws static 3D models on outdoor maps. Everything below is future work. Only 1567 data was checked.

## Next hooks

| Area | Where the hook will enter | Why it does not exist yet |
|---|---|---|
| HD textures | Separate logical size from real size in `GraphicsImage`, then extend the texture hook and the renderer texture arrays and shaders | Requires changes in `OpenGLRenderer.cpp` and two shaders, among the most active upstream files. The base is proven without it (decision 2). |
| 3D models | Billboard creation and drawing, around `AddBillboardIfVisible()` | Static world models are drawn now through `StaticModelSource`. Replacing actor and decoration billboards with models is future work. |
| VR | Splitting scene preparation from drawing, per-eye cameras and `src/Mods/VR/` | VR is outside this delivery. The engine mixes one-time state updates with drawing. |
| Lua game rules | Loading mod Lua scripts in `GameStarter` and `ScriptingSystem` | Lua is used only for debugging. Rule changes alter traces and need their own off-by-default option. |

## HD textures

The next mod replaces world textures with larger images. These are the traps that block it today:

- `GraphicsImage::rgba()` in `src/Engine/Graphics/Image.cpp` asserts that the logical size equals the real image size. Separate logical size from real size before a texture can have a different GPU resolution.
- Texture arrays in `OpenGLRenderer.h` and `OpenGLRenderer.cpp`: terrain has 8 texture units with 256 layers each in `OpenGLRenderer::DrawOutdoorTerrain()`. Buildings have 16 units with 256 layers in `OpenGLRenderer::DrawOutdoorBuildings()`. Interiors have 16 units with 256 layers in `OpenGLRenderer::DrawIndoorFaces()`. A new texture size takes a new unit. When a table fills, the renderer warns and falls back, as in `Texture unit full` and `Texture layer full`.
- Terrain textures must be square and use UV coordinates from 0 to 1 in `resources/shaders/glterrain.frag`. Buildings and interiors use UV in texels and divide by `textureSize()`.
- Sky and 2D draw code divides by the declared texture size. `OpenGLRenderer::DrawIndoorSky()` uses `pFace->GetTexture()->width()` and `height()`. `OpenGLRenderer::DrawOutdoorSky()` uses `pOutdoor->sky_texture->width()` and `height()`. 2D quads in `OpenGLRenderer::DrawQuad2D()` divide by `texture->width()` and `height()`.
- Water animation uses `hdwtr000` to `hdwtr006`, loaded by `levelBitmapNames()` in `src/Engine/Engine.cpp`. Replacing `wtrtyl` has no effect.
- Terrain transition tiles are generated from the original bitmap. `TileGenerator::loadTile()` in `src/Engine/Resources/TileGenerator.cpp` reads `rawBitmap()`. Replacing only the base tile leaves a visible seam.
- Sprites store the palette index in the red channel, and their pixels decide clicks. `Vis::PickBillboards_Mouse()` and `Vis::IsPointInsideD3DBillboard()` in `src/Engine/Graphics/Vis.cpp` check sprite pixels, and `HitMap` in `src/Engine/HitMap.h` queries pixels for hits. World textures do not enter this path, but sprites and icons need their own design.
- The upload uses the declared width with the actual pixel pointer. `glTexSubImage3D` in `OpenGLRenderer::DrawOutdoorTerrain()`, `OpenGLRenderer::DrawOutdoorBuildings()` and `OpenGLRenderer::DrawIndoorFaces()` passes `terraintexturesizes`, `outbuildtexturewidths` and `outbuildtextureheights` or `bsptexturewidths` and `bsptextureheights` together with `texture->rgba().pixels().data()`. Different sizes read outside the buffer or show garbage. `GraphicsImage::width()` and `height()` come from the declared size.
- `resources/shaders/glbspshader.frag` and `resources/shaders/gloutbuild.frag` divide UV by `textureSize(textureArray0, 0)`, the real GPU texture size. A larger texture draws at the wrong scale even when CPU math is correct.
- `BLV_UpdateDoorGeometry()` in `src/Engine/Graphics/Indoor.cpp` uses `face->GetTexture()->width()` and `height()` outside the renderer for door alignment.

The HD hook therefore enters around the texture upload and shader path, not only in `ResourceManager::bitmap()`. It needs a contract with logical size and real size. It does not exist yet because the change touches `OpenGLRenderer.cpp` and shaders, and the same-size foundation is provable without it.

## 3D models

Static world models are available now. A package lists its `.glb` files in `models.json` and `ModelPackages` serves them to the renderer through `StaticModelSource`. `OpenGLRenderer::DrawStaticModels()` calls `OpenGLStaticModels`, which keeps the mesh and textures on the GPU per map and draws them after the outdoor buildings. The parser in `src/Mods/Models/` accepts a restricted GLB subset: triangles, normals, UVs, node translation and rotation and embedded PNG images.

Actors and decorations below still render as billboards. Turning those billboards into 3D models is future work, and the traps below apply to it.

- Actors, decorations and objects pass through `AddBillboardIfVisible()`. The call sites are `PrepareActorsDrawList()` in `src/Engine/Graphics/ActorSprites.cpp`, `OutdoorLocation::PrepareDecorationsRenderList_ODM()` and `OutdoorLocation::DrawSpriteObjects()` in `src/Engine/Graphics/Outdoor.cpp`, and `IndoorLocation::PrepareDecorationsRenderList_BLV()` in `src/Engine/Graphics/Indoor.cpp`.
- Particles and the magic sphere do not pass through it. They use `MakeParticleBillboardAndPush()` and `BillboardSphereSpellFX()`.
- Mouse selection reads the same billboard list. `Vis::PickBillboards_Mouse()`, `Vis::PickBillboards_Keyboard()` and `Vis::getActorsInViewport()` in `src/Engine/Graphics/Vis.cpp` depend on it. A 3D model must keep its entry in the billboard list and only change what is drawn.
- The billboard list holds 500 entries, `pBillboardRenderList` in `OpenGLRenderer.cpp`. `PrepareActorsDrawList()` stops with `Billboards Full` when it is full.

A billboard model hook will enter at billboard preparation or drawing and must keep the billboard list entries in place. The restricted GLB reader and the static model drawing already exist in `src/Mods/Models/` and `OpenGLStaticModels`.

## VR

- Billboards are projected to the screen on the CPU in `Camera3D::projectSprite()` in `src/Engine/Graphics/Camera.cpp`, and sky is projected the same way. Without moving them into 3D space there is no depth between the eyes.
- Preparing the scene and drawing it are mixed. Running `Engine::drawWorld()` twice per frame would repeat work that must happen once: party perception (`checkPartyPerceptionAgainstCurrentMap()` in `Engine::drawWorld()`), map discovery (`UpdateDiscoveredArea()` in `OutdoorLocation::ExecDraw()`), particles (`engine->DrawParticles()` in `IndoorLocation::Draw()` and `OutdoorLocation::Draw()`), and the `ACTOR_VISIBLE` actor attribute, cleared and set in `PrepareActorsDrawList()` and saved with actor attributes.
- The projection and view matrices are built in `OpenGLRenderer::_set_3d_projection_matrix()` and `OpenGLRenderer::_set_3d_modelview_matrix()` in `src/Engine/Graphics/Renderer/OpenGLRenderer.cpp`. The frame is assembled in `Engine::Draw()` in `src/Engine/Engine.cpp`.

The VR module will live in `src/Mods/VR/`, including the OpenXR code, with only small hooks in the engine. It will use a build option `OE_ENABLE_VR` and an option in `[mods]` to enable it at runtime. It does not exist yet because VR is outside this delivery. The first change is to split scene preparation from drawing.

## Lua

- Lua scripts load from `resources/scripts/init.lua` through `ScriptingSystem`, created in `GameStarter::initialize()` in `src/Application/Startup/GameStarter.cpp`. Today scripting is used only for debugging, as `HACKING.md` states.
- A new game rule changes recorded traces. It needs its own option in `[mods]`, off by default, so traces without mods stay identical.

The Lua hook will enter at mod script loading in `GameStarter` or `ScriptingSystem`. It does not exist yet because Lua is only used for debugging and game rules are outside this delivery.
