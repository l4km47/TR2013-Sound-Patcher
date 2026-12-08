# Tomb Raider (2013) Sound Patcher

Fixes **no sound in gameplay and menus while cutscenes still have sound**.

The game log (`Documents\Tomb Raider\Tomb Raider.log`) shows:

```
[SND] FMOD Failed Initialization (Soundcard does not support the minimum features
      needed for this soundsystem (16bit stereo output). ). Switching to NOSOUND mode.
```

The game's built-in FMOD Ex engine auto-selects **WASAPI** output, and that fails on
some USB headsets. Cutscenes use **DirectSound** and work fine. This patcher makes
FMOD use DirectSound and a stereo speaker mode.

## Use

Close the game, then double-click `TR2013-Sound-Patcher.exe` and press **P**.
It finds the game through your Steam libraries (or put the exe in the game folder).

Command line:

```
TR2013-Sound-Patcher.exe status  [GAME_FOLDER]
TR2013-Sound-Patcher.exe patch   [GAME_FOLDER]
TR2013-Sound-Patcher.exe restore [GAME_FOLDER]
```

Run it again after a Steam update or "Verify integrity of game files", because
those put the original exe back.

## Safety

- Only patches the supported Steam build (v1.01, build 9573671, 19,198,000 bytes)
  and checks every original byte first. Any other build is left untouched.
- Saves `TombRaider.exe.original` before the first patch.
- `restore` puts the original bytes back (works even without the backup).
- Refuses to run while the game is running from that folder.
- Writes through a temp file + rename, then re-reads the file to verify.

## Patch details (file offset, VA, original -> new)

| Offset    | VA         | Bytes                | Effect                                      |
|-----------|------------|----------------------|---------------------------------------------|
| 0x2d6b4c  | 0x6d774c   | `6a00` -> `6a06`     | `setOutput(AUTODETECT)` -> `setOutput(DSOUND)` |
| 0x2d6b72  | 0x6d7772   | `ff75fc` -> `6a0290` | `setSpeakerMode(detected)` -> stereo        |
| 0x2d6b80  | 0x6d7780   | `8b45fc` -> `6a0258` | stored speaker mode -> stereo               |
| 0x2d6c0f  | 0x6d780f   | `ff75fc` -> `6a0290` | logged speaker mode -> stereo               |

## Build

```
cargo build --release
```

If linking fails with `LNK1104`, the folder path is too long; set a shorter
`CARGO_TARGET_DIR`, e.g. `C:\build\tr`.
