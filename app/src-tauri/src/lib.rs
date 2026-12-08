//! Tauri-Hülle der App. In M1 zeigt sie nur die Oberfläche, die komplett offline arbeitet.
//! Ab M2 kommen hier die Befehle für Systemzugriff dazu: Presets von der Platte lesen,
//! UnrealBuildTool starten, Editor neu starten (siehe docs/03-architektur.md).

use serde::Serialize;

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

#[cfg_attr(mobile, tauri::mobile_entry_point)]
pub fn run() {
    tauri::Builder::default()
        .invoke_handler(tauri::generate_handler![app_info])
        .run(tauri::generate_context!())
        .expect("Fehler beim Start von UE BaseClass Studio");
}
