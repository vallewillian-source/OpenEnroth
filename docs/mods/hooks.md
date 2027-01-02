# Hooks

A hook is a point where the engine calls into mod code or where the engine treats mod configuration specially. Engine code never includes headers from `Mods/`. Hooks are owned by the engine and implemented under `src/Mods/`.

Every PR that adds or changes a hook updates this file in the same PR.

Line numbers are from 2027-01-01 and will move. Function names are the stable reference.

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

## StaticModelSource: static 3D models

| Item | Value |
|---|---|
| Interface | `src/Engine/ModHooks/StaticModelSource.h`, `StaticModelSource::modelsForMap()` |
| Engine call site | `OpenGLRenderer::DrawStaticModels()` in `src/Engine/Graphics/Renderer/OpenGLRenderer.cpp`, called from `OutdoorLocation::ExecDraw()` in `src/Engine/Graphics/Outdoor.cpp` after `DrawOutdoorBuildings()`, and `OutdoorLocation::Initialize()` in `src/Engine/Graphics/Outdoor.cpp`, which builds `StaticModelCollision` for movement and floor checks |
| Owner | Engine graphics renderer and outdoor collision |
| Implementation | `ModelPackages` in `src/Mods/Models/ModelPackages.cpp`, created by `ModSystem` |
| Installed by | `GameStarter::initialize()` in `src/Application/Startup/GameStarter.cpp`, through `Renderer::setStaticModelSource()` after renderer initialization and through `Engine::setStaticModelSource()` before `Engine::Initialize()` |
| Tests | None yet. |

Contract:

- `modelsForMap(mapFileName)` receives the map table file name, such as `out01.odm`. The collision index asks for the models when an outdoor map initializes, and the renderer asks for them on the first draw of a map.
- Returned models are already in engine world coordinates: Z up, +X east, +Y north. glTF (x, y, z) becomes (x, -z, y), then scaled, rotated by heading (0 east, 90 north) and translated by position.
- Each batch is a triangle list for one material. Materials carry PNG images for color, normal and roughness. Vertex positions and bounds are in model space: glTF (x, y, z) becomes (x, -z, y), then the engine applies `scale`, rotation around Z by `heading - 90` degrees and translation by `position`. Each model also carries `solid`, true unless the `models.json` entry says `"solid": false`.
- The renderer uploads one mesh and one texture set per unique model file, with mipmaps, decoding one PNG at a time and freeing the decoded pixels before the next image, and draws every instance with its placement transform. GPU resources are released when the map changes and when the shaders reload.
- Collision copies the world-space triangle positions of every solid model into a uniform 3D grid and releases the parsed models and texture blobs. Both sides of every triangle are solid. The party body cannot pass through walls, roofs and other obstacles, and turns to slide along them. Triangles fully within 60 cm above the party's feet count as low steps and do not block. Up-facing surfaces flatter than about 26 degrees within that height act as walkable floors and are followed by `ODM_GetFloorLevel()`.
- The pointer is null when `static_models` is off or no package lists any model. With a null pointer nothing is drawn, `StaticModelCollision` stays empty and collision is unchanged.
- Missing or invalid `models.json` or `.glb` files produce a warning and are skipped. The game keeps running.
- Before drawing, the model bounds are tested against the camera frustum and the near and far clip distances. Back faces are culled and depth testing is enabled. The shader uses the same sun, fog and gamma as the outdoor buildings.

## CampaignRules: 1567 campaign profile

| Item | Value |
|---|---|
| Interface | `src/Engine/ModHooks/CampaignRules.h`, `CampaignRules` |
| Engine call sites | `PartyMembers` in `src/Engine/PartyMembers.h`, `Party::Reset` and `Party::createDefaultParty` in `src/Engine/Party.cpp`, target selection, enemy detection and stealth attack damage in `src/Engine/Objects/Actor.cpp`, class skills, item rules, health and mana, incoming damage and the matchlock in `src/Engine/Objects/Character.cpp`, the character sheet skill list and skill caps in `src/Engine/Objects/CharacterEnumFunctions.h` and `src/Engine/Objects/CharacterEnumFunctions.cpp`, `src/GUI/UI/UIHouses.cpp`, `src/GUI/UI/Houses/MagicGuild.cpp`, `src/GUI/UI/NPCTopics.cpp`, `src/GUI/UI/UIPopup.cpp` and `src/Scripting/GameBindings.cpp`, equipment clicks in `src/GUI/UI/UICharacter.cpp`, starting rules after party creation in `src/Application/Game.cpp`, projectile effect in `src/Engine/SpellFxRenderer.cpp`, spell targets and effects in `src/Engine/Spells/CastSpellInfo.cpp`, spell damage, types and quick cast flags in `src/Engine/Spells/Spells.cpp`, spellbook pages in `src/GUI/UI/UISpellbook.cpp`, save validation in `src/Engine/SaveLoad.cpp` and `src/Engine/Snapshots/CompositeSnapshots.cpp` |
| Owner | Engine party, save and spell code |
| Implementation | `Campaign1567Rules` in `src/Mods/Campaign1567/Campaign1567Rules.cpp`, `Stealth` in `src/Mods/Campaign1567/Stealth.cpp` and `Campaign1567Spells` in `src/Mods/Campaign1567/Spells.cpp`, created by `ModSystem` |
| Installed by | `GameStarter::initialize()` in `src/Application/Startup/GameStarter.cpp`, through `Engine::setCampaignRules()` before `Engine::Initialize()` creates the party |
| Config | `[mods] campaign_1567` in `src/Mods/ModConfig.h`, false by default |
| Tests | None yet. |

Contract:

1567 is the sole target of this fork. The MM7 fallback cases below describe the current interface only. They do not require keeping the original MM7 campaign playable and they do not require testing it. New work must not add compatibility paths that exist only for the original game. Owner verification uses the Castelo and the island as appropriate for the change.

- `campaignRules()` returns the installed profile, or the MM7 defaults when the campaign is off. The engine calls it without checking for null, so disabled behavior stays in one place.
- `partySize()` is 4 for MM7 and 5 for the campaign. `PartyMembers` reads it when the party is constructed, so the size is fixed before `new Party()` and every other party limit uses the container `size()`.
- `extraFaces()` is empty for MM7. The campaign returns faces 25 to 29, each with the class and sex of its paired character.
- `classForFace()` and `faceForClass()` implement the class and face pairing of decision D4. They return nullopt for faces or classes without a pair.
- `classRules()` returns null for MM7 classes and when the campaign is off. For a campaign class it returns the base MM7 class used for health and mana, fixed and choice skills, default choices, specialty skills, mastery caps, starting items and their slots, starting spells and the firearm, armor, magic, scroll and cuirass rules.
- With the campaign, `Character::ChangeClass()` sets the fixed skills and default choices of a campaign class, and `Character::GetSkillIdxByOrder()` lists its fixed skills and choice skills. `maxSkillMastery()` applies the specialty and other mastery caps and hides skills outside the class lists, including all magic skills for a class with `allowsMagic` off. It replaces the per-class mastery table lookups in houses, NPC teachers and the Lua binding.
- `Character::canUseItem()` is the single item usability test, called on paperdoll clicks, on held item use and when starting items are equipped. For a campaign class it enforces firearms, armor, shield, helmet, boots, gloves, cuirass, spellbook and spell scroll rules on top of the MM7 skill and race checks. The matchlock uses the blaster shot path with 300 tick recovery, a dark smoke particle trail and the existing fireball explosion sound. Item ids 160 to 164 are named `ITEM_CAMPAIGN_BOW` to `ITEM_CAMPAIGN_CUIRASS` in `CampaignRules.h`.
- `Character::applyCampaignStartingRules()` gives campaign-class characters their starting items and spells after party creation and fills health and mana. It is idempotent, so creation code may call it first.
- `spellRules()` returns nullopt for MM7 spells and when the campaign is off. For the eight campaign spell slots 78 to 81 and 89 to 92 it returns the redefined target, the reused MM7 effect and the MM7 spell whose visuals, damage type and damage formula are reused. Mana cost and recovery stay those of the slot in `pSpellDatas`.
- With the campaign, casting those slots runs the reused effect: First Aid heal, Cure Poison and Cure Disease, Earth Slow on actors in view within `MassSpellDepth`, Light Bolt projectile damage, Stone Skin, Bless on the whole party, Body Regeneration, or Spirit Lash damage plus Mass Fear's afraid buff. `CalcSpellDamage()` redirects the two damage slots to the reused formula, Voz dos Antepassados reports `DAMAGE_SPIRIT`, and only actor-targeted campaign spells keep `SPELL_SHIFT_CLICK_CASTABLE`.
- `spellbookSpells()` returns the four campaign spells of Light and Dark in display order and an empty span for every other school. The spellbook lists only those four on the campaign pages, places them in icon slots 1 to 4 without buttons on the other slots, and never shows the other 14 Light and Dark spells. Without the campaign the spellbook keeps the MM7 lists and slot layout.
- Without the campaign the engine keeps MM7 random draw counts and intervals, including the extra `random(3)` fallback in `Character.cpp`. With the campaign, random targets include the fifth member.
- Stealth shortens the distance at which enemies notice the party while a living Mateira is in the party: 25 percent, plus 2 percent per Furtividade skill point, capped at 60 percent, and halved while the party runs. Enemies that already noticed the party keep the MM7 distances. `updateStealth()` receives the party class, Furtividade level and able-to-act state plus the party position, frame time and walk speed, and tracks running from the movement. `enemyNoticeDistance()` returns its input unchanged when the campaign is off, and the engine calls it for target selection, actor activation and alert levels, and line-of-sight detection. The stealth skill is `SKILL_CAMPAIGN_STEALTH`, which is the free MM7 `SKILL_THIEVERY`.
- Attacking or taking damage calls `breakStealth()`, which suppresses stealth for 5 seconds. The Mateira's first hit against an enemy that had not noticed the party is a stealth attack: `isStealthAttack()` identifies it, `applyStealthAttackBonus()` raises the damage by 50 percent, and `stealthAttackMessage()` supplies the "Ataque furtivo!" status bar text. The skill list of the character sheet shows Furtividade.
- Saves without the campaign write no extra entries and keep the `party.bin` layout checked at `0x16238` bytes. Campaign saves add `camp1567.bin`, a versioned marker, and `party5.bin`, a versioned entry holding the fifth `Character_MM7`, its turn-based recovery time and its Lloyd Beacon PCX images. A campaign save is rejected without the campaign and a save without the marker is rejected with it, without modifying the save file and before the loaded state replaces the current game.

## Mods config exclusion: traces

| Item | Value |
|---|---|
| Engine call site | `shouldSkip()` in `src/Engine/Components/Trace/EngineTraceStateAccessor.cpp` (line 23) |
| Owner | Engine trace |
| Mod side | Section name `mods`, registered by `src/Mods/ModConfig.h` |
| Tests | `src/Mods/Tests/ModConfig_ut.cpp` and the `ModTest` trace test |

`shouldSkip()` returns true for sections named `mods`. Recording skips the section and playback does not reset it. Recorded traces only store options outside their defaults, and playback expects the sections in the patch to exist, so a mod option in a trace would break upstream playback. All mod options stay in `[mods]` or in another section skipped here.

## HudSkinSource: HUD panel frames

| Item | Value |
|---|---|
| Interface | `src/Engine/ModHooks/HudSkinSource.h`, `HudSkinSource::loadPiece()` and `hudPieceTable` |
| Engine call site | `HudSkin` in `src/GUI/Hud/HudSkin.cpp`, used by `HudPainter` in `src/GUI/Hud/HudPainter.cpp` and by the panels |
| Owner | Engine HUD |
| Implementation | `HudSkinPackages` in `src/Mods/HudSkin/HudSkinPackages.cpp`, created by `ModSystem` |
| Installed by | Exposed by `ModSystem::hudSkinSource()`. The panels layer and frame loop wiring land in T04. |
| Config | `[mods] hud_skin` in `src/Mods/ModConfig.h`, false by default |
| Tests | None yet. |

Contract:

- `hudPieceTable` is the fixed contract of the 41 panel frames: file name inside `hud/`, exact PNG size and nine-slice margin. Only `ui_comp_painel.png` and `ui_bib_painel.png` are nine-slice pieces, with a 40 px margin, so callers must not draw them smaller than 80 px on a side.
- `loadPiece(piece)` returns an 8-bit RGBA PNG with straight alpha at the exact contract size, or an empty image.
- A missing, unreadable, wrong-format or wrong-size frame logs one warning per piece and returns an empty image. `HudPainter` draws a plain shape with the art direction palette and the game keeps running.
- `hud_skin` on reads the listed packages even when `asset_packs`, `static_models` and `campaign_1567` are off. The HUD never asks for the campaign profile.
- With `hud_skin` off, `ModSystem::hudSkinSource()` is null and `hud` folders are not read.

## MenuSkinSource: main menu images

| Item | Value |
|---|---|
| Interface | `src/Engine/ModHooks/MenuSkinSource.h`, `MenuSkinSource::loadPiece()` and `menuPieceTable` |
| Engine call site | `GUIWindow_MainMenu` in `src/GUI/UI/UIMainMenu.cpp`, through the decoded image cache next to it |
| Owner | Engine main menu |
| Implementation | `MenuSkinPackages` in `src/Mods/MenuSkin/MenuSkinPackages.cpp`, created by `ModSystem` |
| Installed by | `GameStarter::initialize()` in `src/Application/Startup/GameStarter.cpp`, through `Engine::setMenuSkinSource()` before `Engine::Initialize()` |
| Config | Read from the packages loaded by the enabled `[mods]` package modules, such as `hud_skin`, false by default for every module |
| Tests | None yet. |

Contract:

- `menuPieceTable` is the fixed contract of the 19 main menu images: the background `menu_fundo.png` at 1920x1080, the foliage `menu_folhagem.png` at 1984x1116, the vignette `menu_vinheta.png` at 1920x1080, the logo `menu_logo_1567.png` at 675x450, three petals `menu_petala_1.png` to `menu_petala_3.png` at 32x32 and the twelve option buttons `menu_botao_<option>_<state>.png` at 450x90 for the four options in normal, selected and pressed states. `menuButtonPiece()` maps an option and state to its piece.
- `loadPiece(piece)` returns an 8-bit RGBA PNG with straight alpha at the exact contract size, or an empty image.
- A missing, unreadable, wrong-format or wrong-size image logs one warning per image and returns an empty image. The main menu draws a plain fallback shape for the missing background or buttons and skips the missing layer, and the game keeps running.
- `MenuSkinPackages` indexes `menu/` folders whenever `ModSystem` loads packages, which happens when any package module is enabled. With every module off, `ModSystem::menuSkinSource()` is null and `menu` folders are not read.
- The main menu keeps the decoded images for the whole run. The panels layer caches GPU uploads by image address, so their addresses must not change.
- The main menu draws one pixel of the images per window pixel at 1920x1080, with the background, foliage, vignette and petals in the window and the logo and buttons in the classic logical rectangle converted through `Renderer::MapToPresent()`. Without `fullscreen_hud` it draws the same images through `DrawQuad2D()`.

## GroundDetailSource: splatted ground and ground decals

| Item | Value |
|---|---|
| Interface | `src/Engine/ModHooks/GroundDetailSource.h`, `GroundDetailSource::groundDetailForMap()` |
| Engine call site | `OpenGLRenderer::DrawOutdoorTerrain()` in `src/Engine/Graphics/Renderer/OpenGLRenderer.cpp` |
| Owner | Engine graphics renderer |
| Implementation | `GroundDetailPackages` in `src/Mods/GroundDetail/GroundDetailPackages.cpp`, created by `ModSystem` |
| Installed by | `GameStarter::initialize()` in `src/Application/Startup/GameStarter.cpp`, through `Renderer::setGroundDetailSource()` after renderer initialization |
| Config | `[mods] ground_detail` in `src/Mods/ModConfig.h`, false by default |
| Tests | None yet. |

Contract:

- `groundDetailForMap(mapFileName)` returns the `GroundDetail` of the map, or null when no package provides one. Invalid files log one warning and the classic terrain keeps working.
- The detail carries the splat rectangle in engine world units and its resolution, the RGBA PNG of materials 0 to 3, the grayscale PNG of material 4, five PBR material sets with their `tile_m`, four decal PNG layers with world sizes and the decal placements in engine world coordinates.
- The renderer uploads the two splat maps as 2D textures, packs the five materials into two texture arrays (albedo RGB with roughness in alpha, and normal) and the decals into one texture array, then builds one static mesh of terrain-projected decal quads. Resources are released when the terrain is released.
- Inside the splat rectangle, dry fragments with a weight sum above 0.03 sample the five materials with world UVs, per-cell hash rotation and mirroring with cross-faded borders, a second macro scale, slow color and moisture variation and low frequency luminance noise, perturb the terrain normal with the material normal and add a roughness-driven sun glint. Outside the rectangle, at water cells, at shore pixels with alpha 0 and where the weights sum to zero, the classic path is unchanged.
- Decals are drawn after the terrain with straight alpha blending, depth writes off, polygon offset and per-vertex terrain normals, so they follow the relief and keep the blood decals path untouched.

## Adding a hook

1. Define the narrowest interface that covers the engine call site in `src/Engine/ModHooks/`.
2. Call it from the engine at the single place that owns the behavior. The engine holds a pointer that is null when mods are off.
3. Implement it under `src/Mods/`, expose it through `ModSystem` and install it only from `GameStarter`.
4. Add or update the tests and the row in this file in the same PR.

The planned hooks for HD textures, 3D models, VR and Lua are in [roadmap.md](roadmap.md).
