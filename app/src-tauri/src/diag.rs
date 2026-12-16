//! Protokoll der Verbindungssuche: welches Projekt die App bekam, welche session.json sie gelesen
//! hat und warum der Socket nicht aufging. Steht in `verbindung.log` im Log-Ordner der App
//! (Windows: `%LOCALAPPDATA%\io.github.danceingold.bcs-studio\logs`, macOS:
//! `~/Library/Logs/io.github.danceingold.bcs-studio`) und zusätzlich auf stderr.

use std::io::Write;
use std::path::PathBuf;
use std::sync::{Mutex, OnceLock};
use std::time::{SystemTime, UNIX_EPOCH};

static LOG_FILE: OnceLock<PathBuf> = OnceLock::new();
static LOCK: Mutex<()> = Mutex::new(());

/// Größer wird die Datei nicht, darüber fängt sie neu an.
const MAX_BYTES: u64 = 512 * 1024;

/// Legt den Ordner an und merkt sich die Datei. Einmal beim Start.
pub fn init(dir: PathBuf) {
    if std::fs::create_dir_all(&dir).is_ok() {
        let _ = LOG_FILE.set(dir.join("verbindung.log"));
    }
}

pub fn file() -> Option<PathBuf> {
    LOG_FILE.get().cloned()
}

pub fn log(line: &str) {
    let secs = SystemTime::now().duration_since(UNIX_EPOCH).map(|d| d.as_secs()).unwrap_or(0);
    let day = secs % 86_400;
    let stamped = format!("[{:02}:{:02}:{:02} UTC] {}", day / 3600, day / 60 % 60, day % 60, line);
    eprintln!("bcs: {}", stamped);
    let Some(path) = LOG_FILE.get() else { return };
    let _guard = LOCK.lock();
    if std::fs::metadata(path).map(|m| m.len() > MAX_BYTES).unwrap_or(false) {
        let _ = std::fs::remove_file(path);
    }
    if let Ok(mut f) = std::fs::OpenOptions::new().create(true).append(true).open(path) {
        let _ = writeln!(f, "{}", stamped);
    }
}
