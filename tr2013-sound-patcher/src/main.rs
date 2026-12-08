//! Tomb Raider (2013) sound patcher.
//!
//! The game's built-in FMOD Ex engine auto-selects WASAPI output, which fails on
//! some USB headsets ("FMOD Failed Initialization ... Switching to NOSOUND mode").
//! This tool patches TombRaider.exe so FMOD uses DirectSound (the same path the
//! cutscene player uses) and a stereo speaker mode.
//!
//! Usage:
//!   tr2013-sound-patcher                 interactive menu (double-click)
//!   tr2013-sound-patcher status  [DIR]   show patch state
//!   tr2013-sound-patcher patch   [DIR]   apply the fix
//!   tr2013-sound-patcher restore [DIR]   undo the fix
//! DIR is the game folder; if omitted it is found automatically.

use std::fs;
use std::io::{self, Write};
use std::path::{Path, PathBuf};
use std::process::{Command, ExitCode};

const EXE_NAME: &str = "TombRaider.exe";
const BACKUP_NAME: &str = "TombRaider.exe.original";
/// Size of the supported Steam build (v1.01, build 9573671).
const EXPECTED_SIZE: u64 = 19_198_000;

struct Patch {
    offset: usize,
    original: &'static [u8],
    patched: &'static [u8],
    what: &'static str,
}

const PATCHES: &[Patch] = &[
    Patch {
        offset: 0x2d6b4c, // VA 0x6d774c
        original: &[0x6a, 0x00],
        patched: &[0x6a, 0x06],
        what: "FMOD output: autodetect (WASAPI) -> DirectSound",
    },
    Patch {
        offset: 0x2d6b72, // VA 0x6d7772
        original: &[0xff, 0x75, 0xfc],
        patched: &[0x6a, 0x02, 0x90],
        what: "setSpeakerMode(detected) -> setSpeakerMode(stereo)",
    },
    Patch {
        offset: 0x2d6b80, // VA 0x6d7780
        original: &[0x8b, 0x45, 0xfc],
        patched: &[0x6a, 0x02, 0x58],
        what: "stored speaker mode -> stereo",
    },
    Patch {
        offset: 0x2d6c0f, // VA 0x6d780f
        original: &[0xff, 0x75, 0xfc],
        patched: &[0x6a, 0x02, 0x90],
        what: "logged speaker mode -> stereo",
    },
];

#[derive(PartialEq, Clone, Copy, Debug)]
enum State {
    Original,
    Patched,
    Mixed,
    Unknown,
}

fn patch_state(data: &[u8]) -> State {
    let mut orig = 0;
    let mut done = 0;
    for p in PATCHES {
        let Some(cur) = data.get(p.offset..p.offset + p.original.len()) else {
            return State::Unknown;
        };
        if cur == p.original {
            orig += 1;
        } else if cur == p.patched {
            done += 1;
        } else {
            return State::Unknown;
        }
    }
    match (orig, done) {
        (_, 0) => State::Original,
        (0, _) => State::Patched,
        _ => State::Mixed,
    }
}

// ---------------------------------------------------------------- locating

fn steam_root() -> Option<PathBuf> {
    let out = Command::new("reg")
        .args(["query", r"HKCU\Software\Valve\Steam", "/v", "SteamPath"])
        .output()
        .ok()?;
    let text = String::from_utf8_lossy(&out.stdout);
    text.lines()
        .find(|l| l.contains("SteamPath"))
        .and_then(|l| l.split("REG_SZ").nth(1))
        .map(|p| PathBuf::from(p.trim().replace('/', "\\")))
}

/// Reads every `"path"` entry from Steam's libraryfolders.vdf.
fn steam_libraries(root: &Path) -> Vec<PathBuf> {
    let mut libs = vec![root.to_path_buf()];
    let vdf = root.join("steamapps").join("libraryfolders.vdf");
    if let Ok(text) = fs::read_to_string(vdf) {
        for line in text.lines() {
            let parts: Vec<&str> = line.split('"').collect();
            // line looks like:   "path"   "D:\\SteamLibrary"
            if parts.len() >= 4 && parts[1].eq_ignore_ascii_case("path") {
                libs.push(PathBuf::from(parts[3].replace("\\\\", "\\")));
            }
        }
    }
    libs
}

fn find_game_dir(arg: Option<&str>) -> Result<PathBuf, String> {
    if let Some(a) = arg {
        let p = PathBuf::from(a);
        let dir = if p.is_file() { p.parent().map(Path::to_path_buf).unwrap_or(p) } else { p };
        return if dir.join(EXE_NAME).is_file() {
            Ok(dir)
        } else {
            Err(format!("{} not found in {}", EXE_NAME, dir.display()))
        };
    }
    // 1) next to this patcher
    if let Some(here) = std::env::current_exe().ok().and_then(|e| e.parent().map(Path::to_path_buf)) {
        if here.join(EXE_NAME).is_file() {
            return Ok(here);
        }
    }
    // 2) Steam libraries
    let mut roots: Vec<PathBuf> = steam_root().into_iter().collect();
    roots.push(PathBuf::from(r"C:\Program Files (x86)\Steam"));
    for root in roots {
        for lib in steam_libraries(&root) {
            let dir = lib.join("steamapps").join("common").join("Tomb Raider");
            if dir.join(EXE_NAME).is_file() {
                return Ok(dir);
            }
        }
    }
    Err("Could not find Tomb Raider. Put this patcher in the game folder, \
         or pass the folder: tr2013-sound-patcher patch \"D:\\...\\Tomb Raider\""
        .into())
}

/// True if this exact TombRaider.exe is in use (i.e. the game is running from it).
/// A running exe cannot be opened for exclusive write: ERROR_SHARING_VIOLATION (32).
fn game_running(dir: &Path) -> bool {
    use std::os::windows::fs::OpenOptionsExt;
    match fs::OpenOptions::new().write(true).share_mode(0).open(dir.join(EXE_NAME)) {
        Ok(_) => false,
        Err(e) => e.raw_os_error() == Some(32),
    }
}

// ---------------------------------------------------------------- actions

fn load(dir: &Path) -> Result<Vec<u8>, String> {
    let path = dir.join(EXE_NAME);
    fs::read(&path).map_err(|e| format!("Cannot read {}: {}", path.display(), e))
}

/// Writes via a temp file + rename so a crash never leaves a half-written exe.
fn save(dir: &Path, data: &[u8]) -> Result<(), String> {
    let path = dir.join(EXE_NAME);
    let tmp = dir.join("TombRaider.exe.patching");
    fs::write(&tmp, data).map_err(|e| format!("Cannot write {}: {} (try Run as administrator)", tmp.display(), e))?;
    fs::rename(&tmp, &path).map_err(|e| {
        let _ = fs::remove_file(&tmp);
        format!("Cannot replace {}: {}", path.display(), e)
    })
}

fn describe(state: State) -> &'static str {
    match state {
        State::Original => "NOT patched (original game file)",
        State::Patched => "PATCHED (sound fix applied)",
        State::Mixed => "PARTLY patched",
        State::Unknown => "UNKNOWN version (different game build - not supported)",
    }
}

fn status(dir: &Path) -> Result<State, String> {
    let data = load(dir)?;
    let state = patch_state(&data);
    println!("Game folder : {}", dir.display());
    println!("File size   : {} bytes{}", data.len(),
        if data.len() as u64 == EXPECTED_SIZE { "" } else { "  (not the expected build!)" });
    println!("Status      : {}", describe(state));
    let backup = dir.join(BACKUP_NAME);
    println!("Backup      : {}", if backup.is_file() { backup.display().to_string() } else { "none".into() });
    Ok(state)
}

fn check_writable_state(dir: &Path) -> Result<Vec<u8>, String> {
    if game_running(dir) {
        return Err("Tomb Raider is running. Close the game first.".into());
    }
    let data = load(dir)?;
    if data.len() as u64 != EXPECTED_SIZE || patch_state(&data) == State::Unknown {
        return Err("This TombRaider.exe is a different build than the one this patcher was made for. \
                    Nothing was changed."
            .into());
    }
    Ok(data)
}

fn patch(dir: &Path) -> Result<(), String> {
    let mut data = check_writable_state(dir)?;
    if patch_state(&data) == State::Patched {
        println!("Already patched. Nothing to do.");
        return Ok(());
    }
    let backup = dir.join(BACKUP_NAME);
    if !backup.is_file() && patch_state(&data) == State::Original {
        fs::write(&backup, &data).map_err(|e| format!("Cannot create backup: {} (try Run as administrator)", e))?;
        println!("Backup saved: {}", backup.display());
    }
    for p in PATCHES {
        data[p.offset..p.offset + p.patched.len()].copy_from_slice(p.patched);
        println!("  + {}", p.what);
    }
    save(dir, &data)?;
    let check = patch_state(&load(dir)?);
    if check != State::Patched {
        return Err(format!("Verification failed: file is now {}", describe(check)));
    }
    println!("Done. In-game sound fix applied.");
    Ok(())
}

fn restore(dir: &Path) -> Result<(), String> {
    let mut data = check_writable_state(dir)?;
    if patch_state(&data) == State::Original {
        println!("Game file is already original. Nothing to do.");
        return Ok(());
    }
    // Reverse the bytes in place; this works even if the backup is missing.
    for p in PATCHES {
        data[p.offset..p.offset + p.original.len()].copy_from_slice(p.original);
        println!("  - {}", p.what);
    }
    save(dir, &data)?;
    let check = patch_state(&load(dir)?);
    if check != State::Original {
        return Err(format!("Verification failed: file is now {}", describe(check)));
    }
    println!("Done. Original game file restored.");
    Ok(())
}

// ---------------------------------------------------------------- UI

fn prompt(msg: &str) -> String {
    print!("{}", msg);
    let _ = io::stdout().flush();
    let mut s = String::new();
    let _ = io::stdin().read_line(&mut s);
    s.trim().to_ascii_lowercase()
}

fn interactive() -> Result<(), String> {
    println!("Tomb Raider (2013) Sound Patcher v{}", env!("CARGO_PKG_VERSION"));
    println!("Fixes: no sound in gameplay/menus while cutscenes still have sound.\n");
    let dir = find_game_dir(None)?;
    let state = status(&dir)?;
    println!();
    match state {
        State::Unknown => return Err("Unsupported game build. Nothing was changed.".into()),
        State::Patched => {
            if prompt("[R] Restore original   [Q] Quit : ") == "r" {
                restore(&dir)?;
            }
        }
        _ => {
            if prompt("[P] Patch (fix sound)   [Q] Quit : ") == "p" {
                patch(&dir)?;
            }
        }
    }
    Ok(())
}

fn usage() {
    println!("Tomb Raider (2013) Sound Patcher v{}\n", env!("CARGO_PKG_VERSION"));
    println!("Usage:");
    println!("  tr2013-sound-patcher                 interactive menu");
    println!("  tr2013-sound-patcher status  [DIR]   show patch state");
    println!("  tr2013-sound-patcher patch   [DIR]   apply the sound fix");
    println!("  tr2013-sound-patcher restore [DIR]   undo the sound fix");
    println!("\nDIR = Tomb Raider game folder (found automatically if omitted).");
}

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let cmd = args.first().map(|s| s.to_ascii_lowercase());
    let dir_arg = args.get(1).map(String::as_str);

    let result = match cmd.as_deref() {
        None => {
            let r = interactive();
            if let Err(e) = &r {
                eprintln!("\nERROR: {}", e);
            }
            prompt("\nPress Enter to close...");
            return if r.is_ok() { ExitCode::SUCCESS } else { ExitCode::FAILURE };
        }
        Some("status") => find_game_dir(dir_arg).and_then(|d| status(&d).map(|_| ())),
        Some("patch") => find_game_dir(dir_arg).and_then(|d| patch(&d)),
        Some("restore") | Some("unpatch") => find_game_dir(dir_arg).and_then(|d| restore(&d)),
        Some("-h") | Some("--help") | Some("help") | Some("/?") => {
            usage();
            Ok(())
        }
        Some(other) => Err(format!("Unknown command '{}'. Use --help.", other)),
    };
    match result {
        Ok(()) => ExitCode::SUCCESS,
        Err(e) => {
            eprintln!("ERROR: {}", e);
            ExitCode::FAILURE
        }
    }
}
