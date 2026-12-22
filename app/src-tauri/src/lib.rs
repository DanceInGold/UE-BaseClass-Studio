//! Tauri-Hülle der App. Die Oberfläche läuft auch im Browser. Hier steht nur, was Zugriff auf das
//! System braucht: die session.json des Plugins lesen, das Projekt bauen und den Editor starten
//! (siehe docs/03-architektur.md und unreal.rs).

mod bridge_socket;
mod diag;
mod unreal;

use serde::{Deserialize, Serialize};
use std::path::{Path, PathBuf};
use std::sync::Arc;
use tauri::Manager;

#[derive(Serialize)]
struct AppInfo {
    version: &'static str,
    os: &'static str,
}

/// Version und Betriebssystem, damit die Oberfläche weiß, dass sie in der Desktop-Hülle läuft.
#[tauri::command]
fn app_info() -> AppInfo {
    AppInfo {
        version: env!("CARGO_PKG_VERSION"),
        os: std::env::consts::OS,
    }
}

/// Der Teil der session.json, den die App zum Verbinden braucht.
#[derive(Serialize, Deserialize, Debug, PartialEq)]
struct Credentials {
    port: u16,
    token: String,
}

/// Nimmt den Projektordner oder den Pfad der .uproject-Datei und liefert den Projektordner.
fn project_dir(input: &str) -> PathBuf {
    let trimmed = input.trim().trim_matches('"');
    let path = Path::new(trimmed);
    let is_uproject = path
        .extension()
        .map(|e| e.eq_ignore_ascii_case("uproject"))
        .unwrap_or(false);
    match (is_uproject, path.parent()) {
        (true, Some(parent)) => parent.to_path_buf(),
        _ => path.to_path_buf(),
    }
}

fn read_session_at(input: &str) -> Result<Credentials, String> {
    let result = read_session_inner(input);
    match &result {
        Ok(c) => diag::log(&format!("session.json für \"{}\" gelesen: Port {}", input, c.port)),
        Err(e) => diag::log(&format!("session.json für \"{}\" nicht lesbar: {}", input, e)),
    }
    result
}

fn read_session_inner(input: &str) -> Result<Credentials, String> {
    let dir = project_dir(input);
    if !dir.is_dir() {
        return Err(format!("Den Ordner {} gibt es nicht.", dir.display()));
    }
    let file = dir.join("Saved").join("BaseClassStudio").join("session.json");
    let text = std::fs::read_to_string(&file).map_err(|e| {
        if e.kind() == std::io::ErrorKind::NotFound {
            format!(
                "In {} läuft kein Editor mit dem Plugin BaseClass Studio ({} fehlt).",
                dir.display(),
                file.display()
            )
        } else {
            format!("{} ist nicht lesbar: {}", file.display(), e)
        }
    })?;
    // Eine BOM am Anfang tolerieren (docs/adr/0006).
    serde_json::from_str::<Credentials>(text.trim_start_matches('\u{feff}'))
        .map_err(|e| format!("{} ist nicht lesbar: {}", file.display(), e))
}

/// Liest Port und Token, die das Plugin beim Start des Editors ablegt. Die Oberfläche fragt vor
/// jedem Verbindungsversuch neu, weil das Token bei jedem Start des Editors wechselt.
#[tauri::command]
fn read_session(project_dir: String) -> Result<Credentials, String> {
    read_session_at(&project_dir)
}

/// Projekt aus der Kommandozeile (`--project <Pfad>`). So öffnet das Plugin die App gleich mit dem
/// richtigen Projekt (FR-E07).
#[tauri::command]
fn launch_project() -> Option<String> {
    let args = std::env::args().collect::<Vec<_>>();
    let project = unreal::project_from_args(&args);
    diag::log(&format!("Kommandozeile: {:?} → Projekt: {:?}", args, project));
    project
}

/// Ansicht aus der Kommandozeile (`--view world`). So öffnet das Plugin die App gleich an der Weltkarte.
#[tauri::command]
fn launch_view() -> Option<String> {
    unreal::view_from_args(&std::env::args().collect::<Vec<_>>())
}

/// Wo das Verbindungsprotokoll liegt, damit die Oberfläche es bei Fehlern nennen kann.
#[tauri::command]
fn diag_log_file() -> Option<String> {
    diag::file().map(|p| p.display().to_string())
}

#[cfg_attr(mobile, tauri::mobile_entry_point)]
pub fn run() {
    tauri::Builder::default()
        .manage(Arc::new(unreal::Running::default()))
        .manage(Arc::new(bridge_socket::Sockets::default()))
        .setup(|app| {
            if let Ok(dir) = app.path().app_log_dir() {
                diag::init(dir);
            }
            diag::log(&format!("Start: UE BaseClass Studio {} auf {}", env!("CARGO_PKG_VERSION"), std::env::consts::OS));
            Ok(())
        })
        .invoke_handler(tauri::generate_handler![
            app_info,
            read_session,
            launch_project,
            launch_view,
            diag_log_file,
            bridge_socket::bridge_open,
            bridge_socket::bridge_send,
            bridge_socket::bridge_close,
            unreal::unreal_info,
            unreal::unreal_run,
            unreal::unreal_cancel,
            unreal::unreal_start_editor
        ])
        .run(tauri::generate_context!())
        .expect("Fehler beim Start von UE BaseClass Studio");
}

#[cfg(test)]
mod tests {
    use super::*;

    fn temp_project(name: &str) -> PathBuf {
        let dir = std::env::temp_dir().join(format!("bcs-session-test-{}-{}", name, std::process::id()));
        let _ = std::fs::remove_dir_all(&dir);
        std::fs::create_dir_all(dir.join("Saved").join("BaseClassStudio")).unwrap();
        dir
    }

    #[test]
    fn liest_port_und_token() {
        let dir = temp_project("ok");
        let json = "\u{feff}{ \"protocolVersion\": 1, \"port\": 38510, \"token\": \"abc\", \"project\": \"SpaceGame\" }";
        std::fs::write(dir.join("Saved").join("BaseClassStudio").join("session.json"), json).unwrap();
        let expected = Credentials { port: 38510, token: "abc".into() };
        assert_eq!(read_session_at(dir.to_str().unwrap()).unwrap(), expected);
        // Auch der Pfad der .uproject-Datei führt zum Projektordner.
        let uproject = dir.join("SpaceGame.uproject");
        assert_eq!(read_session_at(uproject.to_str().unwrap()).unwrap(), expected);
        std::fs::remove_dir_all(&dir).unwrap();
    }

    #[test]
    fn meldet_verstaendlich_wenn_kein_editor_laeuft() {
        let dir = temp_project("leer");
        let err = read_session_at(dir.to_str().unwrap()).unwrap_err();
        assert!(err.contains("läuft kein Editor"), "{}", err);
        assert!(read_session_at("/gibt/es/nicht").unwrap_err().contains("gibt es nicht"));
        std::fs::remove_dir_all(&dir).unwrap();
    }
}
