# TR2013 Sound Patcher

A small command-line tool that fixes missing gameplay sound in **Tomb Raider (2013), Steam v1.01**, by patching `TombRaider.exe`.

> **The [TR2013 Mod](../tr2013-mod/README.md) now does this.** The mod applies the same sound fix in memory without changing the exe, and adds more features. Use this patcher only if you don't want the mod.

## The problem it fixes

On some USB headsets, FMOD (the game's audio engine) fails to start its default WASAPI output and switches to "no sound". Cutscenes still have sound because they play through the Bink video library. The game's log, `Documents\Tomb Raider\Tomb Raider.log`, then shows:

```
FMOD Failed Initialization (...). Switching to NOSOUND mode.
```

The patch makes FMOD use DirectSound in stereo, which works on these headsets.

## Usage

Run `TR2013-Sound-Patcher.exe` with no arguments for an interactive menu, or:

```
TR2013-Sound-Patcher.exe status  [GAME_DIR]   show whether the exe is patched
TR2013-Sound-Patcher.exe patch   [GAME_DIR]   apply the sound fix
TR2013-Sound-Patcher.exe restore [GAME_DIR]   undo it (original bytes back)
```

`GAME_DIR` is optional. Without it, the tool finds the game through Steam's library folders.

- Close the game first. The tool refuses to write while `TombRaider.exe` is in use.
- `patch` keeps a backup copy, `TombRaider.exe.original`, and checks the exe size and the original bytes at every patch site before changing anything.
- Run `patch` again after a Steam update or "Verify integrity of game files", because both restore the original exe.

## What it changes

Addresses are for image base `0x400000`, with file offsets in brackets.

| Address | Bytes | Effect |
|---|---|---|
| `0x6d774c` (`0x2d6b4c`) | `6a00` → `6a06` | `setOutput(AUTODETECT)` → `setOutput(DSOUND)`: the actual fix |
| `0x6d7772` (`0x2d6b72`) | `ff75fc` → `6a0290` | speaker mode: stereo |
| `0x6d7780` (`0x2d6b80`) | `8b45fc` → `6a0258` | speaker mode: stereo |
| `0x6d780f` (`0x2d6c0f`) | `ff75fc` → `6a0290` | speaker mode: stereo |

## Build

Rust (stable, `x86_64-pc-windows-msvc`):

```
cargo build --release
```

If linking fails with `LNK1104` in a deeply nested folder, set a short `CARGO_TARGET_DIR`, for example `set CARGO_TARGET_DIR=C:\t`.
