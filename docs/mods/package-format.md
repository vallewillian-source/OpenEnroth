# Package format

A mod package is a folder under `~/.openenroth/mods/<id>/` with a `mod.json` manifest.

## Layout

```text
~/.openenroth/mods/example-texture/
  mod.json
  bitmaps/hhm3ch.png
~/.openenroth/mods/1567-nau/
  mod.json
  models.json
  models/caravela.glb
~/.openenroth/mods/1567-ui/
  mod.json
  hud/ui_bib_painel.png
  menu/menu_fundo.png
~/.openenroth/mods/chao-1618/
  mod.json
  chao.json
  splat.png
  ground/terra-batida-albedo.png
  models.json
  models/pedras-soltas-a.glb
```

`bitmaps/` is read by the `AssetPacks` module. A PNG in `bitmaps/` replaces the entry with the same name in `bitmaps.lod`, ignoring case and the `.png` suffix. The PNG must have the same width and height as the original.

`models/` is read by the `Models` module, which also needs a `models.json` file at the package root. Model files stay in `models/`. The module draws the models on outdoor maps and makes their triangles solid for party movement and floor checks unless the entry sets `"solid": false`, in the same world transform described below. Meshes and textures are uploaded once per model file and shared by all of its instances. The GLB parser accepts one embedded buffer, triangle primitives with `POSITION`, `NORMAL`, `TEXCOORD_0` and indices, scene nodes with translation and rotation only, materials with base color, normal and metallic-roughness PNG images, and no extensions.

`hud/` is read by the `HudSkin` module. It holds the 41 HUD panel frames listed in `src/Engine/ModHooks/HudSkinSource.h` (`hudPieceTable`), one PNG per state, with the file name and pixel size of the contract. Each file is an 8-bit RGBA PNG with straight alpha. `ui_comp_painel.png` and `ui_bib_painel.png` are 128x128 nine-slice frames with a 40 px margin. Unknown `.png` files in `hud/` produce a warning and are ignored. Frames are decoded on the first request.

`menu/` is read by the main menu skin. It holds the 19 main menu images listed in `src/Engine/ModHooks/MenuSkinSource.h` (`menuPieceTable`): the background landscape, the foreground foliage, the vignette, the logo, three falling petals and the four option buttons in normal, selected and pressed states. Each file is an 8-bit RGBA PNG with straight alpha and the pixel size of the contract. Unknown `.png` files in `menu/` produce a warning and are ignored. Images are decoded on the first request. The main menu skin has no option of its own and reads `menu/` from the packages loaded by the enabled modules, such as `hud_skin`.

`ground/` holds the splat, material and decal PNG files referenced by a package `chao.json` of the `GroundDetail` module. The JSON also lists the splat rectangle, the five material layers, the decal layers and the decal placements. The module draws the splatted PBR ground and the ground decals inside the splat rectangle on the outdoor map, and leaves the classic per-cell terrain outside it. Files in `ground/` are only read through `chao.json`.

Other folders, such as `sprites/` and `icons/`, produce a warning and are ignored. Sprites and icons need separate work because their pixels decide clicks.

## Model list

A package lists its models in `models.json`:

```json
{"models": [{"map": "out01.odm", "file": "models/caravela.glb",
  "position": [19610, 2714, 0], "heading": 245, "scale": 100, "solid": false}]}
```

| Field | Rule |
|---|---|
| `map` | Required. Map file name as stored in the map table, such as `out01.odm`. |
| `file` | Required. Relative path inside the package, starting with `models/`. |
| `position` | Required. `[x, y, z]` in engine world units. 100 units equal one metre. |
| `heading` | Required. Degrees, `0` points east and `90` points north. |
| `scale` | Required. Engine units per glTF metre. Must be positive. |
| `solid` | Optional boolean, default `true`. `false` draws the model without adding its triangles to party collision and floor checks. |
| Unknown field | Logs a warning. The entry is still used. |

In the `.glb`, Y is up and the bow points to `-Z`. The engine converts glTF (x, y, z) to (x, -z, y), then scales, rotates by `heading` and translates by `position`. A model entry that fails validation is skipped with a warning and the other entries still load.

## Manifest

```json
{
  "format": 1,
  "id": "example-texture",
  "name": "Example texture",
  "version": "1.0.0",
  "author": "OpenEnroth fork",
  "license": "CC0-1.0"
}
```

| Field | Rule |
|---|---|
| `format` | Required. Only `1` is accepted. Incompatible changes increase the number. |
| `id` | Required. Lowercase letters, digits and hyphens only. Must equal the package folder name. |
| `name` | Required. Non-empty text. |
| `version` | Required. Non-empty text. |
| `author` | Optional in code. Fill it in every package. |
| `license` | Optional in code. Fill it in every package. |
| Unknown field | Logs a warning. The package stays valid. |

The manifest parser checks presence and type of every required field by itself. The project JSON macro accepts missing fields silently, so it is not used for validation.

## Configuration

Packages are enabled by `[mods]` in `openenroth.ini`:

```ini
[mods]
asset_packs = true
static_models = true
hud_skin = true
ground_detail = true
packages = example-texture, 1567-nau, 1567-ui
```

- `asset_packs` enables the texture module. The default is `false`.
- `static_models` enables the 3D models module, which draws the listed models and makes them solid for the party. The default is `false`.
- `hud_skin` enables the HUD skin module. The default is `false`.
- `ground_detail` enables the ground detail module, which draws splatted PBR ground and ground decals from `chao.json`. The default is `false`.
- `packages` is a comma-separated list of package folder names in load order. **Only packages listed in `packages` are loaded.** A folder that exists under `~/.openenroth/mods/` but is not listed is ignored.
- Each module reads packages only when its own option is `true`. A module set to `false` stays off even when `packages` lists package names. `hud_skin` on its own reads the listed packages, without another module enabled. With every module off, the `mods` folder is not read.
- Entries are trimmed, empty entries are dropped and a repeated name keeps its first occurrence.
- Changes take effect after restarting the game.
- With every module disabled the `mods` folder is not read and no hooks are installed.
- An upstream OpenEnroth binary ignores the `[mods]` section when reading the file but removes it when it saves `openenroth.ini` on exit.

## Load order and conflicts

Packages load in the order they appear in `packages`. When two packages replace the same bitmap, the last package in the list wins. The log reports the conflict and the winning package. The engine's `MergingFileSystem` uses the opposite precedence, so do not assume its order here.

Files in a `bitmaps` folder are sorted when indexed, so the result does not depend on the file system listing order. Two files in one package that differ only by case produce a warning and one of them is used.

Model entries from all packages for the same map load in package order and each entry draws separately. A model file is read once per map entry, when the map is drawn for the first time.

HUD frames use the same order per piece: when two packages contain the same frame, the last package wins and the log reports the conflict and the winning package.

## Behavior of bad packages and files

Loading a package never stops the game. Problems produce a log warning and the affected package or file is skipped:

| Situation | Result |
|---|---|
| Package folder or `mod.json` missing | Package skipped with a warning that names the folder and path. |
| Manifest unreadable or invalid | Package skipped with a warning that names the manifest and the reason. |
| Invalid package name in `packages`, such as `../x` | Entry skipped with a warning. Plain folder names with lowercase letters, digits and hyphens only. |
| Unsupported folder in a package | Warning naming the folder. Its contents are not read. |
| PNG unreadable, corrupt or wrong size | Warning with package, path, expected size and found size. The entry is removed from the index and the original bitmap is kept. The warning appears once. |
| Package listed but missing | The package is skipped and the other listed packages still load. |
| `models.json` unreadable, invalid or missing `models` | Warning naming the package and path. The package's models are skipped. |
| Model entry with bad field or unsafe path | Warning naming the entry and reason. The entry is skipped. |
| Model file missing, unreadable or invalid GLB | Warning naming the package, path and reason. The model is skipped. The warning appears once. |
| Unsupported GLB feature, such as tangents, node scale, extensions or a non-PNG image | Warning naming the package, path and feature. The model is skipped. |
| HUD frame missing from all packages | Warning naming the frame the first time the game requests it. The HUD draws a plain fallback shape. |
| HUD frame unreadable, not an 8-bit RGBA PNG or wrong size | Warning naming the package, path, reason and expected size. The warning appears once per frame. The HUD draws a plain fallback shape. |
| Unknown `.png` file in `hud/` | Warning naming the package and file. The file is ignored. |
| Menu image missing from all packages | Warning naming the image the first time the menu requests it. The menu draws a plain fallback shape or skips the layer. |
| Menu image unreadable, not an 8-bit RGBA PNG or wrong size | Warning naming the package, path, reason and expected size. The warning appears once per image. The menu draws a plain fallback shape or skips the layer. |
| Unknown `.png` file in `menu/` | Warning naming the package and file. The file is ignored. |

PNG files are not decoded at load. The first request for a texture or HUD frame decodes its PNG. After a warning the bad entry is removed, so the message does not repeat on every draw.
