# Package format

A mod package is a folder under `~/.openenroth/mods/<id>/` with a `mod.json` manifest.

## Layout

```text
~/.openenroth/mods/example-texture/
  mod.json
  bitmaps/hhm3ch.png
```

`bitmaps/` is the only folder read today. A PNG in `bitmaps/` replaces the entry with the same name in `bitmaps.lod`, ignoring case and the `.png` suffix. The PNG must have the same width and height as the original.

Other folders, such as `sprites/` and `icons/`, produce a warning and are ignored. Sprites and icons need separate work because their pixels decide clicks.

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
packages = example-texture
```

- `asset_packs` enables the texture module. The default is `false`.
- `packages` is a comma-separated list of package folder names in load order. **Only packages listed in `packages` are loaded.** A folder that exists under `~/.openenroth/mods/` but is not listed is ignored.
- Both options are needed to see a texture change. `asset_packs = false` leaves the module off even when `packages` lists package names.
- Entries are trimmed, empty entries are dropped and a repeated name keeps its first occurrence.
- Changes take effect after restarting the game.
- With every module disabled the `mods` folder is not read and no hooks are installed.
- An upstream OpenEnroth binary ignores the `[mods]` section when reading the file but removes it when it saves `openenroth.ini` on exit.

## Load order and conflicts

Packages load in the order they appear in `packages`. When two packages replace the same bitmap, the last package in the list wins. The log reports the conflict and the winning package. The engine's `MergingFileSystem` uses the opposite precedence, so do not assume its order here.

Files in a `bitmaps` folder are sorted when indexed, so the result does not depend on the file system listing order. Two files in one package that differ only by case produce a warning and one of them is used.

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

PNG files are not decoded at load. The first request for a texture decodes its PNG. After a warning the bad entry is removed, so the message does not repeat on every draw.
