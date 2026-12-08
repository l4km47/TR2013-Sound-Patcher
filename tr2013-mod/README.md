# TR2013 Mod

A mod DLL for **Tomb Raider (2013), Steam version v1.01 (build 9573671)** that loads with the game. `TombRaider.exe` stays untouched on disk; the DLL makes all of its changes in memory.

## Features

| Feature | Default | What it does |
|---|---|---|
| Sound fix | on | Forces FMOD to DirectSound in stereo. Without this the game has no sound in menus and gameplay on some USB headsets, because FMOD's WASAPI output fails on them. Cutscenes had sound either way. |
| Skip launcher | on | Starts straight into the game, the same as the game's own `-nolauncher` switch. |
| Mouse smoothing off | on | Turns off the game's built-in mouse smoothing so the camera follows the mouse directly. |
| Intro skip | on | Logs every movie the game opens and skips the ones listed in the ini. On this install the game played no intro movies, so the list starts empty. |
| In-game menu | on | Press **Insert** for a menu with every cheat and option (details below). |

### Cheats (single-player only, off by default)

| Key | Cheat | What it does |
|---|---|---|
| F5 | Infinite ammo | Shots don't use up ammo. |
| F6 | No reload | The magazine never empties, so you never reload. |
| F7 | God mode | Lara takes no damage. Scripted deaths, like a fatal fall or a failed QTE, can still kill her. |
| F8 | Unlimited salvage + free skills | Upgrades at camps don't use up salvage, and buying skills doesn't cost skill points. |

Every cheat checks the game's own "local player" test, so only Lara is affected. Enemies still use up ammo, reload and take damage. Each toggle shows a short on-screen message and is saved to the ini, so it stays on or off after a restart.

### In-game menu

- **Insert** opens and closes it. It appears at the **top-right**.
- Click the checkboxes with the mouse, or use **Up/Down** and **Enter**. **Esc** also closes it.
- Drag the title bar to move it. The position is saved. **Move to top-right** puts it back.
- While the menu is open, the game gets no mouse or keyboard input, so the camera stays still and clicks don't fire your weapon. The mod draws its own cursor.
- **Show active cheats on screen** lists the cheats that are on at the top-left.

## Install

The mod replaces `binkw32.dll` (the game's video library) with a proxy that loads the real one.

1. Close the game.
2. In the game folder (`...\steamapps\common\Tomb Raider`), rename `binkw32.dll` to **`binkw32_original.dll`**.
3. Copy `out\binkw32.dll` from this project into the game folder.
4. Start the game from Steam as usual.

On first start the mod creates `TR2013Mod.ini` and `TR2013Mod.log` in the game folder.

If you used the exe sound patch from `TR2013-Sound-Patcher.exe` before, you can leave it or run `TR2013-Sound-Patcher.exe restore`. The mod works with either the original or the patched exe.

### Why `binkw32.dll`

A `version.dll` proxy is the usual approach, but it doesn't work here: the way Steam starts the game, Windows loads `version.dll` from System32 and ignores the copy in the game folder. `binkw32.dll` only exists in the game folder, so the game always loads the mod.

## Uninstall

1. Close the game.
2. Delete `binkw32.dll` from the game folder.
3. Rename `binkw32_original.dll` back to `binkw32.dll`.

You can delete `TR2013Mod.ini` and `TR2013Mod.log` as well. Without the mod, gameplay sound stops working again on affected headsets.

## After a Steam update or "Verify integrity"

**Verify integrity of game files** puts the original `binkw32.dll` back, which removes the mod and its sound fix. To get it back, repeat the install steps: rename Steam's `binkw32.dll` to `binkw32_original.dll` and copy the mod in again. Your `TR2013Mod.ini` is kept.

If an update changes `TombRaider.exe`, the mod's version check fails and it disables itself. The game then runs unmodified, and the log says `Unsupported game build`. The addresses have to be found again for the new build.

## Settings: `TR2013Mod.ini`

The in-game menu and hotkeys write to this file. You can also edit it with the game closed.

```ini
[Features]
SoundFix=1
SkipLauncher=1
NoMouseSmoothing=1
SkipIntros=1
LogMovies=1
Overlay=1            ; 0 = no menu or on-screen messages (F5-F8 still work)

[Intro]
SkipMovies=          ; comma-separated parts of movie names, e.g. legal,logo

[Cheats]
InfiniteAmmo=0
NoReload=0
GodMode=0
UnlimitedSalvageXP=0

[Hotkeys]            ; Windows virtual-key codes
Menu=0x2D            ; Insert
InfiniteAmmo=0x74    ; F5
NoReload=0x75        ; F6
GodMode=0x76         ; F7
UnlimitedSalvageXP=0x77 ; F8

[Overlay]
ShowHud=1
ScalePercent=125     ; menu size
MenuX=-1             ; saved menu position, -1 = top-right
MenuY=-1

[Research]           ; developer use, see below
WatchAddress=0
WatchSize=4
```

## Troubleshooting

Check `TR2013Mod.log` in the game folder first. A healthy start looks like this:

```
TR2013 Mod v1.1.0 loaded into ...\TombRaider.exe
Build check OK (Steam v1.01 build 9573671), image base 0x...
Sound fix (FMOD DirectSound + stereo): ON
Skip launcher: ON
Mouse smoothing off: ON
Hook RemoveAmmo @0x00875610: installed
Hook MagazineDec @0x0083AC7F: installed
Hook AdjustHealth @0x005C17C0: installed
Input hooks: 6 of 6 installed
Cheat Infinite ammo          ready
...
Overlay: ready (1920x1080, ...)
```

- **No log file at all:** the mod didn't load. Check that `binkw32.dll` is the mod's file (about 660 KB, against about 210 KB for the original) and that `binkw32_original.dll` exists.
- **Error box "binkw32_original.dll is missing next to binkw32.dll":** step 2 of the install was skipped. Rename the original DLL as described, or uninstall the mod.
- **`Unsupported game build`:** the exe isn't the supported version (see above).
- **No sound:** the game's own log, `Documents\Tomb Raider\Tomb Raider.log`, should show `Speaker Mode: 2` and no `FMOD Failed` line.

## How it works

| File | Purpose |
|---|---|
| `src/proxy_bink.cpp`, `src/binkw32.def` | Forward all 77 Bink exports to `binkw32_original.dll`. Export names keep their stdcall decoration (`_BinkOpen@8`), which is why the stubs are `__stdcall`. |
| `src/dllmain.cpp` | Loads the real DLL, checks the game build, and starts everything else. |
| `src/features.cpp` | Byte patches for the sound fix, launcher skip and mouse smoothing, plus the `BinkOpen` intro filter. |
| `src/hooks.cpp` | Cheat hooks, and blocks game input while the menu is open. |
| `src/cheats.cpp` | Cheat table, toggling, on-screen messages. |
| `src/overlay.cpp` | D3D11 `Present` hook and the Dear ImGui menu. |
| `src/config.cpp`, `src/log.cpp`, `src/patch.cpp` | Ini file, log file, code-patching helpers. |
| `src/research.cpp` | Developer tool: logs which game code writes a memory address (hardware breakpoint), set through `[Research]` in the ini. |

The addresses below are for the original image base `0x400000`. The game uses ASLR, so the mod adds the actual load offset at runtime. Before writing anything, every patch site is checked against its expected original bytes.

| Address | What |
|---|---|
| `0x6d774c` and 3 more | FMOD `setOutput(DSOUND)` and stereo speaker mode |
| `0x53d4bd` | `-nolauncher` check forced on |
| `0xcefb70`, `0xcf076e`, `0xcf188d`, `0xcf1974` | `EnableMouseSmoothing` reads forced off |
| `0x875610` | `Inventory::RemoveAmmo`. Covers every shot and all salvage spending (salvage is the inventory item `Ammo/Salvage`, id at `0x236FA84`). |
| `0x83ac7f` | Magazine decrement in the weapon fire function |
| `0x5c17c0` | `HealthComponent::AdjustHealth` |
| `0x9a40cc` | Skill points `-= cost` when buying a skill |

Lara check: instance flags `(+94) & 0x400`, then `instance+168 → +20` is the player object, then `player+0x2DC4 == 0` (local player).

## Build

Requires Visual Studio with the C++ x86 tools (built with MSVC 14.51). Dear ImGui v1.91.9 is included in `third_party/imgui` (MIT license).

```
build.bat
```

The output is `out\binkw32.dll` (32-bit).
