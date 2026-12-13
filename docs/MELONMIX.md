# melonMix support

[melonMix](https://github.com/vitor251093/KHMelonMix) is a melonDS fork that rebuilds how a game looks and plays on a computer: the DS's two screens merged into one, high resolution textures, replacement music and cutscenes, extra buttons. It does so with *plugins*, one per game. This fork has the same plugin system, so a melonMix project can be built on it.

It comes from melonMix's `blackmagic3_mm2` branch, the one on melonDS's current renderer. A game that has no plugin and no assets folder runs as it does in melonDS.

## What a project can be made of

| | Needs | For |
|---|---|---|
| [Texture pack](#the-assets-folder) | PNG files | any game, nothing to program |
| [Lua plugin](#lua-plugins) | a script | trying out a screen layout, reading the game's memory |
| [C++ plugin](#c-plugins) | building melonDS | everything: layout, music, cutscenes, extra buttons, settings |

Textures and screen layouts need an OpenGL renderer (Config > Video settings > OpenGL, either Classic or Compute shader). The software renderer ignores them.

**Online play**: plugins stop while a [rollback session](NETPLAY.md) runs, and come back when it ends. They write to the game's memory and change its inputs, which would put the two computers out of sync.

## The assets folder

melonDS looks for a folder named `assets` in these places, and uses the first one it finds:

1. the folder in the `MELON_MIX_ASSETS` environment variable (the assets folder itself)
2. the folder melonDS was started from (on macOS: `Contents` in the app bundle)
3. `Image/melon` in the folder melonDS was started from
4. melonDS's configuration folder

```
assets/
  <game>/
    textures/        replacement textures
      index.ini
      <id>.png
    textures_tmp/    textures exported from the game
    audio/           replacement music
      bgm.ini
      bgm<number>.wav (or .flac)
      <pack>/        the same files, for an audio pack
```

`<game>` is the game code as a decimal number, unless the plugin names it otherwise (`gameFolderName()`). The game code is four letters (`YBLE`, say), read as a little-endian number: `python3 -c "print(int.from_bytes(b'YBLE', 'little'))"`. What goes wrong with the assets is written to `plugin-error.log`, in the configuration folder.

### Textures

1. In `melonDS.toml`, in the configuration folder, with melonDS closed, add this and start the game:

   ```toml
   [<game>]
   ExportTextures = true
   ```

   The 3D textures the game shows are written to `textures_tmp`, one PNG each. The file's name is the texture's id.
2. Copy the ones to replace to `textures` and edit them, keeping their names. An image's sides must be powers of two; it can be larger than the original.
3. Set `ExportTextures` back to `false` and restart.

`index.ini` is only needed for a file that is not named after its id, and for animations:

```ini
1946854938-32=sky.png
2869986039-96.type=animation
2869986039-96.frames.0=water0.png
2869986039-96.frames.0.time=500
2869986039-96.frames.1=water1.png
2869986039-96.frames.1.time=500
```

Times are in milliseconds. Only 3D textures can be replaced, not 2D backgrounds and sprites.

### Music

Needs a C++ plugin that knows where the game keeps its music. `bgm<number>.wav` or `bgm<number>.flac` replaces that music; `bgm.ini` can point a number to another file (`bgm12=battle.flac`). Files in the chosen audio pack's folder come first.

## Lua plugins

Open a game, then System > Lua Script, and open a script. [testPlugin.lua](../luaScripts/testPlugin.lua) shows the bottom screen as a small map over the top one, and shrinks the game's 3D image; K turns the map on and off. It needs the rest of [luaScripts](../luaScripts) next to it.

```lua
dofile "MelonMixLibrary.lua"
AddGameCode(0xFFFFFFFF)   -- the games it is for; 0xFFFFFFFF is all of them

local map = Push2DShapeData(ShapeBuilder2D:square()
    :fromBottomScreen()
    :fromPosition(0, 0)
    :withSize(256, 192)
    :placeAtCorner(_corner.TopLeft)
    :sourceScale(0.5)
    :hudScale(5)
    :build(1.0))          -- aspect ratio, relative to 4:3
SetCompositionShapes{map}
SetGameScene(1)           -- any new number: draws the shapes again

function Update()         -- every frame
end
```

- **Layout**: `Push2DShapeData`, `Push3DShapeData`, then `Set2DShapes` (the top screen's 2D layers), `Set3DShapes` (its 3D polygons) and `SetCompositionShapes` (either screen's final image, and the only one that can take from the bottom screen); `ResetShapeBuffers`, `SetGameScene`
- **Game**: `AddGameCode`, `ClearGameCodes`, `GetGameCode`
- **Memory** (reading only): `Readu8`, `Readu16`, `Readu32`, `Reads8`, `Reads16`, `Reads32`
- **Input**: `NDSTapDown`, `NDSTapUp` (the touch screen), `GetMouse`, `HeldKeys`, `GetJoyStick`; from the library, `KeyHeld` and `KeyPress`
- **Other**: `StateSave`, `StateLoad`, `print`, `MelonClear`; drawing over the window with `MakeCanvas`, `Text`, `Rect`, `DrawImage`...

A script gets all of Lua's standard library, files and programs included: only open scripts you trust. A C++ plugin for the same game comes before a Lua one.

## C++ plugins

A plugin is a class derived from `Plugin` ([Plugin.h](../src/plugins/Plugin.h)):

1. Copy [PluginTemplate.h](../src/plugins/PluginTemplate.h) and [.cpp](../src/plugins/PluginTemplate.cpp) in `src/plugins` under a new name, and set the game codes. `isCart()` says which games it is for.
2. Add the class to `LOAD_PLUGINS` and its header to the includes in [PluginManager.cpp](../src/plugins/PluginManager.cpp). The first plugin there that takes a game gets it.
3. Add the `.cpp` to [src/CMakeLists.txt](../src/CMakeLists.txt), next to the other plugins, and [build melonDS](../BUILD.md).

What it can override:

| | |
|---|---|
| `detectGameScene` | which part of the game is running, from its memory (`nds->ARM9Read32(...)`) |
| `renderer_topScreen_2DShapes`, `renderer_topScreen_3DShapes`, `renderer_composition` | the layout, as in Lua; up to 32 2D shapes |
| `renderer_brightnessMode` | how the DS's screen fades apply to it |
| `getAspectRatioAddress` | where the game keeps its 3D aspect ratio, for widescreen |
| `gameFolderName` | the assets folder's name, and the one of its settings in `melonDS.toml` |
| `applyAddonKeysToInputMaskOrTouchControls` | extra buttons, listed in `customKeyMappingNames` and `customKeyMappingLabels` by the constructor, and set in Config > Input and hotkeys |
| `applyTouchKeyMaskToTouchControls`, `overrideMouseTouchCoords` | camera and mouse control of the touch screen |
| `isBackgroundMusicReplacementImplemented`, `getMidiBgmId`, ... | replacement music |
| `replacementCutsceneFilePath`, `getMobiCutsceneByAddress`, `detectTopScreenMobiCutsceneAddress`, ... | replacement cutscenes |
| `loadConfigs`, `overrideConfigs` | its settings, and the ones it forces on melonDS |
| `onLoadROM`, `onLoadState` | starting over |

The plugins for Kingdom Hearts 358/2 Days and Re:coded (the fullest), Harvest Moon DS Cute and Metroid Prime Hunters are the ones melonMix has, and good examples. Their assets are not included.

### Settings

A plugin's settings are in `melonDS.toml`, under `[<game>]`, and some of them in Config > Plugin settings: `DisableEnhancedGraphics`, `DisableSingleScreenMode`, `FastForwardLoadingScreens`, `ExportTextures`, `FullscreenOnStartup`, `HUDScale`, `CameraSensitivity`, `AudioPack`.

## Differences from melonMix

- The program keeps melonDS's name, icon and configuration folder; there is no launcher.
- melonMix's main branch is on melonDS's old renderer, so what only exists there is missing: its newer cutscene player with subtitles and a pause menu, translations, and the latest work on the Kingdom Hearts plugins.
- Qt 6 is required.
