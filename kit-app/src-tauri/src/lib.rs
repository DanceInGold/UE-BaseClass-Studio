//! Desktop-Hülle des Gebäude-Studios: die Bibliothek im Unreal-Projekt (library.rs) und der Weg nach Blender (blender.rs).

mod blender;
mod library;

use serde::Serialize;
use std::path::{Path, PathBuf};

#[derive(Serialize)]
struct Project {
    dir: PathBuf,
    name: String,
}

/// Nimmt den Projektordner oder die .uproject-Datei.
#[tauri::command]
fn open_project(path: String) -> Result<Project, String> {
    let given = PathBuf::from(path.trim().trim_matches('"'));
    let is_uproject = |p: &Path| p.extension().map(|e| e.eq_ignore_ascii_case("uproject")).unwrap_or(false);
    let dir = if given.is_file() && is_uproject(&given) { given.parent().map(Path::to_path_buf).unwrap_or_default() } else { given };
    let files = std::fs::read_dir(&dir).map_err(|_| format!("Den Ordner {} gibt es nicht.", dir.display()))?;
    let file = files.filter_map(|f| f.ok().map(|f| f.path())).find(|p| is_uproject(p)).ok_or(format!("Keine .uproject-Datei in {}.", dir.display()))?;
    Ok(Project { name: file.file_stem().map(|s| s.to_string_lossy().to_string()).unwrap_or_default(), dir })
}

/// Projekt aus `--project <Pfad>`, sonst das vom letzten Aufruf von update-tool.mjs, wenn die App noch im Repo liegt.
#[tauri::command]
fn start_project() -> Option<String> {
    let args: Vec<String> = std::env::args().collect();
    if let Some(at) = args.iter().position(|a| a == "--project") {
        if let Some(project) = args.get(at + 1) {
            return Some(project.clone());
        }
    }
    let exe = std::env::current_exe().ok()?;
    exe.ancestors().find_map(|dir| {
        let text = std::fs::read_to_string(dir.join("out").join("update-tool.json")).ok()?;
        Some(serde_json::from_str::<serde_json::Value>(&text).ok()?.get("project")?.as_str()?.to_string())
    })
}

#[cfg_attr(mobile, tauri::mobile_entry_point)]
pub fn run() {
    tauri::Builder::default()
        .manage(library::Known::default())
        .invoke_handler(tauri::generate_handler![
            open_project,
            start_project,
            library::library_list,
            library::library_modules,
            library::library_texture,
            library::library_save_kit,
            library::library_save_modules,
            library::library_save_variants,
            library::library_copy,
            library::library_create,
            library::library_remove,
            library::library_to_unreal,
            library::material_create,
            library::material_save,
            library::material_texture,
            blender::blender_open,
            blender::blender_open_house
        ])
        .run(tauri::generate_context!())
        .expect("Fehler beim Start des Gebäude-Studios");
}
