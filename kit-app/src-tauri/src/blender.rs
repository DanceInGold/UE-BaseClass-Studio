//! Öffnet einen Bausatz in Blender. Das Blender-Plugin steckt in der App und wird installiert, wenn es fehlt oder älter ist.
//!
//! Der Auftrag liegt als Datei in `<projekt>/BuildingLibrary/.blender/open.json`. Ein Blender, das schon für dieses Projekt offen
//! ist, holt ihn dort ab (blender/bcs_building_kit/studio.py) und meldet sich mit alive.json. Sonst startet ein neues.

use crate::library;
use serde::Deserialize;
use serde_json::json;
use std::path::{Path, PathBuf};
use std::process::{Command, Stdio};
use std::time::{Duration, SystemTime};
use tauri::Manager;

static ADDON: &[u8] = include_bytes!(concat!(env!("OUT_DIR"), "/addon.zip"));
const REPO: &str = "user_default";
/// So alt darf das Lebenszeichen sein. Blender schreibt es jede Sekunde.
const ALIVE: Duration = Duration::from_secs(4);

#[derive(Deserialize)]
pub struct House {
    wide: u32,
    deep: u32,
    floors: u32,
    kind: String,
    seed: u32,
}

/// Ein Modul, das es im Bausatz noch nicht gibt. `like`: eine Kopie dieses Moduls, sonst ein Kasten.
#[derive(Deserialize, serde::Serialize)]
pub struct NewModule {
    slot: String,
    name: String,
    like: String,
}

/// Die neueste Version zuerst: "Blender 5.1" vor "Blender 4.10" vor "Blender 4.2".
fn newest_first(mut names: Vec<String>) -> Vec<String> {
    let numbers = |name: &String| name.split(|c: char| !c.is_ascii_digit()).filter_map(|n| n.parse::<u32>().ok()).collect::<Vec<_>>();
    names.sort_by_key(|name| std::cmp::Reverse(numbers(name)));
    names
}

fn names(dir: &Path) -> Vec<String> {
    std::fs::read_dir(dir).into_iter().flatten().filter_map(|f| f.ok()).map(|f| f.file_name().to_string_lossy().to_string()).collect()
}

/// Dieselben Orte wie scripts/lib/blender.mjs.
fn places() -> Vec<PathBuf> {
    let var = |name: &str| std::env::var_os(name).map(PathBuf::from);
    let on_path = |name: &str| std::env::var_os("PATH").map(|all| std::env::split_paths(&all).map(|dir| dir.join(name)).collect::<Vec<_>>()).unwrap_or_default();
    if cfg!(windows) {
        let roots: Vec<PathBuf> = [var("ProgramFiles"), var("ProgramFiles(x86)"), var("LOCALAPPDATA").map(|dir| dir.join("Programs"))].into_iter().flatten().collect();
        let mut found: Vec<PathBuf> = Vec::new();
        for root in &roots {
            let base = root.join("Blender Foundation");
            found.extend(newest_first(names(&base)).iter().map(|name| base.join(name).join("blender.exe")));
        }
        found.extend(roots.iter().map(|root| root.join("Steam").join("steamapps").join("common").join("Blender").join("blender.exe")));
        found.extend(on_path("blender.exe"));
        found
    } else if cfg!(target_os = "macos") {
        let home = var("HOME").unwrap_or_default();
        let mut apps: Vec<PathBuf> = Vec::new();
        for base in [PathBuf::from("/Applications"), home.join("Applications")] {
            let known = names(&base).into_iter().filter(|name| name.to_lowercase().starts_with("blender") && name.to_lowercase().ends_with(".app")).collect();
            apps.extend(newest_first(known).iter().map(|name| base.join(name)));
        }
        apps.push(home.join("Library/Application Support/Steam/steamapps/common/Blender/Blender.app"));
        let mut found: Vec<PathBuf> = apps.iter().map(|app| app.join("Contents/MacOS/Blender")).collect();
        found.extend(on_path("blender"));
        found
    } else {
        on_path("blender")
    }
}

fn find_blender(given: Option<&str>) -> Result<PathBuf, String> {
    match given.map(|g| PathBuf::from(g.trim().trim_matches('"'))) {
        None => places().into_iter().find(|p| p.is_file()).ok_or("Blender nicht gefunden. Oben rechts beim Projekt lässt sich der Ordner eintragen, in dem es liegt.".into()),
        Some(path) => [path.clone(), path.join("Contents/MacOS/Blender"), path.join("blender.exe"), path.join("blender")]
            .into_iter()
            .find(|p| p.is_file())
            .ok_or(format!("Unter {} liegt kein Blender.", path.display())),
    }
}

fn hidden(cmd: &mut Command) -> &mut Command {
    #[cfg(windows)]
    {
        use std::os::windows::process::CommandExt;
        const CREATE_NO_WINDOW: u32 = 0x0800_0000;
        cmd.creation_flags(CREATE_NO_WINDOW);
    }
    cmd
}

/// Installiert das Plugin, wenn diese App ein anderes mitbringt als beim letzten Mal.
fn install(blender: &Path, data: &Path) -> Result<(), String> {
    if ADDON.is_empty() {
        return Err("Diese App wurde ohne das Blender-Plugin gebaut. Bitte pnpm kits:build ausführen.".into());
    }
    let sum = ADDON.iter().fold(0xcbf2_9ce4_8422_2325u64, |h, b| (h ^ u64::from(*b)).wrapping_mul(0x0100_0000_01b3));
    let stamp = format!("{:016x} {}", sum, blender.display());
    let known = data.join("addon.txt");
    if std::fs::read_to_string(&known).map(|text| text == stamp).unwrap_or(false) {
        return Ok(());
    }
    std::fs::create_dir_all(data).map_err(|e| e.to_string())?;
    let zip = data.join("bcs_building_kit.zip");
    std::fs::write(&zip, ADDON).map_err(|e| format!("{}: {}", zip.display(), e))?;
    let done = hidden(Command::new(blender).args(["--command", "extension", "install-file", "-r", REPO, "-e"]).arg(&zip)).stdin(Stdio::null()).output().map_err(|e| format!("Blender lässt sich nicht starten: {}", e))?;
    if !done.status.success() {
        let text = format!("{}{}", String::from_utf8_lossy(&done.stdout), String::from_utf8_lossy(&done.stderr));
        return Err(format!("Blender hat das Plugin nicht angenommen. Es braucht Blender 4.2 oder neuer.\n{}", text.trim()));
    }
    std::fs::write(&known, stamp).map_err(|e| e.to_string())
}

fn is_alive(file: &Path) -> bool {
    file.metadata().and_then(|m| m.modified()).ok().and_then(|t| SystemTime::now().duration_since(t).ok()).map(|age| age < ALIVE).unwrap_or(false)
}

#[tauri::command(async)]
pub fn blender_open(app: tauri::AppHandle, project: String, id: String, select: Vec<String>, add: Option<NewModule>, house: House, blender: Option<String>) -> Result<String, String> {
    library::own(&project, &id)?;
    let task = json!({
        "project": project, "kit": id, "select": select, "add": add,
        "house": { "wide": house.wide, "deep": house.deep, "floors": house.floors, "kind": house.kind, "seed": house.seed },
    });
    hand_task(&app, &project, blender, task, "In die App übernehmen")
}

/// Ein bekanntes echtes Gebäude: Blender bekommt seine Form als Vorlage und als Rohbau.
#[tauri::command(async)]
pub fn blender_open_house(app: tauri::AppHandle, project: String, id: String, template: String, blender: Option<String>) -> Result<String, String> {
    library::put_template(&project, &id, &template)?;
    hand_task(&app, &project, blender, json!({ "project": project, "building": id }), "Haus ans Spiel übergeben")
}

/// Legt den Auftrag hin und startet Blender, wenn keines offen ist. `button`: womit es dort fertig ist.
fn hand_task(app: &tauri::AppHandle, project: &str, blender: Option<String>, task: serde_json::Value, button: &str) -> Result<String, String> {
    let folder = Path::new(project).join(library::LIBRARY).join(".blender");
    std::fs::create_dir_all(&folder).map_err(|e| e.to_string())?;
    let file = folder.join("open.json");
    let write = || {
        let part = folder.join("open.json.part");
        std::fs::write(&part, task.to_string()).and_then(|_| std::fs::rename(&part, &file)).map_err(|e| format!("{}: {}", file.display(), e))
    };
    if is_alive(&folder.join("alive.json")) {
        write()?;
        return Ok("Blender ist schon offen und holt sich den Auftrag.".into());
    }
    let blender = find_blender(blender.as_deref())?;
    install(&blender, &app.path().app_data_dir().map_err(|e| e.to_string())?)?;
    write()?;
    // Der Pfad kommt über die Umgebung, damit Leerzeichen und Umlaute nicht durch eine Zeile Python müssen
    let start = format!("import bl_ext.{}.bcs_building_kit.studio as studio; studio.start()", REPO);
    Command::new(&blender)
        .args(["--python-expr", &start])
        .env("BCS_STUDIO_FOLDER", &folder)
        .stdin(Stdio::null())
        .stdout(Stdio::null())
        .stderr(Stdio::null())
        .spawn()
        .map_err(|e| format!("Blender lässt sich nicht starten: {}", e))?;
    Ok(format!("Blender startet. Drücke dort „{}“, wenn du fertig bist.", button))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn neueste_version_zuerst() {
        let names = ["Blender 4.2", "Blender 5.1", "Blender 4.10"].map(String::from).to_vec();
        assert_eq!(newest_first(names), ["Blender 5.1", "Blender 4.10", "Blender 4.2"]);
    }

    #[test]
    fn falscher_pfad_wird_genannt() {
        assert!(find_blender(Some("/gibt/es/nicht")).unwrap_err().contains("/gibt/es/nicht"));
    }
}
