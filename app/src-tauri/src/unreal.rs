//! Projekt bauen und den Editor starten (M2b). Dasselbe wie `scripts/unreal.mjs`, nur ohne Node:
//! Engine finden, Projektdateien erzeugen, UnrealBuildTool aufrufen, Editor starten.
//!
//! Die App darf hier nur Programme der Engine starten, die dieses Modul selbst zusammensetzt
//! (Build-Skript, Editor). Ein Pfad zu einem beliebigen Programm kommt von der Oberfläche nie an.
//! Was je Betriebssystem anders ist, steht in `Platform` (docs/adr/0006).

use serde::{Deserialize, Serialize};
use std::collections::HashMap;
use std::io::{BufRead, BufReader, Read, Write};
use std::path::{Path, PathBuf};
use std::process::{Command, Stdio};
use std::sync::{Arc, Mutex};
use tauri::ipc::Channel;

/// Engine-Version, wenn die .uproject keine nennt.
pub const ENGINE_VERSION: &str = "5.8";

struct Platform {
    name: &'static str,
    target: &'static str,
    build: &'static [&'static str],
    editor: &'static [&'static str],
}

#[cfg(target_os = "windows")]
const PLATFORM: Platform = Platform {
    name: "Windows",
    target: "Win64",
    build: &["Engine", "Build", "BatchFiles", "Build.bat"],
    editor: &["Engine", "Binaries", "Win64", "UnrealEditor.exe"],
};
#[cfg(target_os = "macos")]
const PLATFORM: Platform = Platform {
    name: "macOS",
    target: "Mac",
    build: &["Engine", "Build", "BatchFiles", "Mac", "Build.sh"],
    editor: &["Engine", "Binaries", "Mac", "UnrealEditor.app", "Contents", "MacOS", "UnrealEditor"],
};
#[cfg(not(any(target_os = "windows", target_os = "macos")))]
const PLATFORM: Platform = Platform {
    name: "Linux",
    target: "Linux",
    build: &["Engine", "Build", "BatchFiles", "Linux", "Build.sh"],
    editor: &["Engine", "Binaries", "Linux", "UnrealEditor"],
};

fn home() -> PathBuf {
    std::env::var_os(if cfg!(windows) { "USERPROFILE" } else { "HOME" })
        .map(PathBuf::from)
        .unwrap_or_default()
}

/// Standardort des Epic Games Launchers für eine Version.
fn default_engine_dir(version: &str) -> Option<PathBuf> {
    if cfg!(target_os = "windows") {
        Some(PathBuf::from(format!("C:\\Program Files\\Epic Games\\UE_{}", version)))
    } else if cfg!(target_os = "macos") {
        Some(PathBuf::from(format!("/Users/Shared/Epic Games/UE_{}", version)))
    } else {
        None
    }
}

fn launcher_list() -> Option<PathBuf> {
    if cfg!(target_os = "windows") {
        let base = std::env::var_os("PROGRAMDATA").map(PathBuf::from).unwrap_or_else(|| PathBuf::from("C:\\ProgramData"));
        Some(base.join("Epic").join("UnrealEngineLauncher").join("LauncherInstalled.dat"))
    } else if cfg!(target_os = "macos") {
        Some(home().join("Library/Application Support/Epic/UnrealEngineLauncher/LauncherInstalled.dat"))
    } else {
        None
    }
}

fn install_ini() -> Option<PathBuf> {
    if cfg!(target_os = "windows") {
        None
    } else if cfg!(target_os = "macos") {
        Some(home().join("Library/Application Support/Epic/UnrealEngine/Install.ini"))
    } else {
        Some(home().join(".config/Epic/UnrealEngine/Install.ini"))
    }
}

fn read_text(path: &Path) -> Option<String> {
    std::fs::read_to_string(path).ok().map(|t| t.trim_start_matches('\u{feff}').to_string())
}

// ---- Engine-Listen lesen ------------------------------------------------------------------------

/// `LauncherInstalled.dat`: Version ("5.8") → Ordner.
pub fn parse_launcher_installed(text: &str) -> HashMap<String, String> {
    #[derive(Deserialize)]
    struct Item {
        #[serde(rename = "AppName", default)]
        app_name: String,
        #[serde(rename = "InstallLocation", default)]
        install_location: String,
    }
    #[derive(Deserialize)]
    struct List {
        #[serde(rename = "InstallationList", default)]
        list: Vec<Item>,
    }
    let mut out = HashMap::new();
    if let Ok(parsed) = serde_json::from_str::<List>(text.trim_start_matches('\u{feff}')) {
        for item in parsed.list {
            if let Some(version) = item.app_name.strip_prefix("UE_") {
                let valid = version.split('.').count() == 2 && version.split('.').all(|p| !p.is_empty() && p.chars().all(|c| c.is_ascii_digit()));
                if valid && !item.install_location.is_empty() {
                    out.insert(version.to_string(), item.install_location);
                }
            }
        }
    }
    out
}

/// `Install.ini` (macOS, Linux): `{GUID}` → Ordner selbst gebauter Engines.
pub fn parse_install_ini(text: &str) -> HashMap<String, String> {
    let mut out = HashMap::new();
    let mut in_section = false;
    for raw in text.trim_start_matches('\u{feff}').lines() {
        let line = raw.trim();
        if line.starts_with('[') {
            in_section = line.eq_ignore_ascii_case("[installations]");
        } else if in_section {
            if let Some((k, v)) = line.split_once('=') {
                out.insert(k.trim().to_uppercase(), v.trim().to_string());
            }
        }
    }
    out
}

/// Ausgabe von `reg query "HKCU\Software\Epic Games\Unreal Engine\Builds"`: `{GUID}` → Ordner.
pub fn parse_reg_query(text: &str) -> HashMap<String, String> {
    let mut out = HashMap::new();
    for line in text.lines() {
        if !line.starts_with(char::is_whitespace) {
            continue;
        }
        let mut parts = line.trim().splitn(2, "REG_SZ");
        if let (Some(k), Some(v)) = (parts.next(), parts.next()) {
            let (k, v) = (k.trim(), v.trim());
            if !k.is_empty() && !v.is_empty() {
                out.insert(k.to_uppercase(), v.to_string());
            }
        }
    }
    out
}

fn is_version(s: &str) -> bool {
    let parts: Vec<&str> = s.split('.').collect();
    parts.len() == 2 && parts.iter().all(|p| !p.is_empty() && p.chars().all(|c| c.is_ascii_digit()))
}

/// Orte, an denen die Engine zu einer `EngineAssociation` liegen kann.
fn association_candidates(association: &str) -> Vec<PathBuf> {
    let mut out = Vec::new();
    if association.is_empty() {
        return out;
    }
    if is_version(association) {
        if let Some(text) = launcher_list().as_deref().and_then(read_text) {
            if let Some(dir) = parse_launcher_installed(&text).get(association) {
                out.push(PathBuf::from(dir));
            }
        }
        out.extend(default_engine_dir(association));
    } else {
        let key = association.to_uppercase();
        let map = if cfg!(target_os = "windows") {
            hidden(Command::new("reg").args(["query", "HKCU\\Software\\Epic Games\\Unreal Engine\\Builds"]))
                .output()
                .ok()
                .filter(|o| o.status.success())
                .map(|o| parse_reg_query(&String::from_utf8_lossy(&o.stdout)))
        } else {
            install_ini().as_deref().and_then(read_text).map(|t| parse_install_ini(&t))
        };
        if let Some(dir) = map.and_then(|m| m.get(&key).cloned()) {
            out.push(PathBuf::from(dir));
        }
    }
    out
}

// ---- Projekt und Engine ---------------------------------------------------------------------------

#[derive(Debug, Clone, Serialize, PartialEq)]
#[serde(rename_all = "camelCase")]
pub struct Project {
    pub file: PathBuf,
    pub dir: PathBuf,
    pub name: String,
    pub engine_association: String,
    /// Fehlt bei reinen Blueprint-Projekten.
    pub editor_target: Option<String>,
}

/// Nimmt den Projektordner oder die .uproject-Datei.
pub fn find_project(input: &str) -> Result<Project, String> {
    let path = PathBuf::from(input.trim().trim_matches('"'));
    let file = if path.is_file() {
        if !path.extension().map(|e| e.eq_ignore_ascii_case("uproject")).unwrap_or(false) {
            return Err(format!("Keine .uproject-Datei: {}", path.display()));
        }
        path
    } else if path.is_dir() {
        let found: Vec<PathBuf> = std::fs::read_dir(&path)
            .map_err(|e| format!("{} ist nicht lesbar: {}", path.display(), e))?
            .filter_map(|e| e.ok().map(|e| e.path()))
            .filter(|p| p.extension().map(|e| e.eq_ignore_ascii_case("uproject")).unwrap_or(false))
            .collect();
        match found.len() {
            1 => found.into_iter().next().unwrap(),
            0 => return Err(format!("Keine .uproject-Datei in {}.", path.display())),
            _ => return Err(format!("Mehrere .uproject-Dateien in {}.", path.display())),
        }
    } else {
        return Err(format!("Projekt nicht gefunden: {}", path.display()));
    };
    let text = read_text(&file).ok_or_else(|| format!("{} ist nicht lesbar.", file.display()))?;
    let json: serde_json::Value = serde_json::from_str(&text).map_err(|e| format!("{} ist nicht lesbar: {}", file.display(), e))?;
    let dir = file.parent().map(Path::to_path_buf).unwrap_or_default();
    let name = file.file_stem().map(|s| s.to_string_lossy().to_string()).unwrap_or_default();
    Ok(Project {
        editor_target: editor_target(&dir, &name),
        engine_association: json.get("EngineAssociation").and_then(|v| v.as_str()).unwrap_or("").to_string(),
        file,
        dir,
        name,
    })
}

/// `Source/<Name>Editor.Target.cs`, sonst das erste `*Editor.Target.cs`, ohne Source-Ordner keins.
pub fn editor_target(dir: &Path, name: &str) -> Option<String> {
    let source = dir.join("Source");
    if !source.is_dir() {
        return None;
    }
    let mut targets: Vec<String> = std::fs::read_dir(&source)
        .ok()?
        .filter_map(|e| e.ok().map(|e| e.file_name().to_string_lossy().to_string()))
        .filter(|f| f.to_lowercase().ends_with("editor.target.cs"))
        .collect();
    targets.sort();
    let own = format!("{}editor.target.cs", name.to_lowercase());
    let chosen = targets.iter().find(|f| f.to_lowercase() == own).or_else(|| targets.first());
    Some(match chosen {
        Some(f) => f[..f.len() - ".Target.cs".len()].to_string(),
        None => format!("{}Editor", name),
    })
}

#[derive(Debug, Clone)]
pub struct Engine {
    pub dir: PathBuf,
    pub build_script: PathBuf,
    pub editor: PathBuf,
}

fn join_all(base: &Path, parts: &[&str]) -> PathBuf {
    parts.iter().fold(base.to_path_buf(), |p, s| p.join(s))
}

/// Erst der Ordner aus den Einstellungen der App, dann UE_ROOT, dann die EngineAssociation, dann der Standardort.
pub fn find_engine(explicit: Option<&str>, association: &str) -> Result<Engine, String> {
    let mut candidates: Vec<PathBuf> = Vec::new();
    candidates.extend(explicit.filter(|s| !s.trim().is_empty()).map(|s| PathBuf::from(s.trim())));
    candidates.extend(std::env::var_os("UE_ROOT").map(PathBuf::from));
    candidates.extend(association_candidates(association));
    candidates.extend(default_engine_dir(ENGINE_VERSION));
    let mut seen = Vec::new();
    candidates.retain(|c| if seen.contains(c) { false } else { seen.push(c.clone()); true });
    match candidates.iter().find(|d| join_all(d, PLATFORM.build).is_file()) {
        Some(dir) => Ok(Engine { dir: dir.clone(), build_script: join_all(dir, PLATFORM.build), editor: join_all(dir, PLATFORM.editor) }),
        None => {
            let version = if association.is_empty() { ENGINE_VERSION } else { association };
            let list: Vec<String> = candidates.iter().map(|c| format!("  {}", c.display())).collect();
            Err(format!(
                "Unreal Engine {} nicht gefunden ({}).{}\nDen Ordner der Installation in den Einstellungen angeben.",
                version,
                PLATFORM.name,
                if list.is_empty() { String::new() } else { format!("\nGesucht in:\n{}", list.join("\n")) }
            ))
        }
    }
}

// ---- Prozesse ---------------------------------------------------------------------------------------

/// Unter Windows kein Konsolenfenster für Hilfsprogramme und das Build-Skript.
fn hidden(cmd: &mut Command) -> &mut Command {
    #[cfg(windows)]
    {
        use std::os::windows::process::CommandExt;
        const CREATE_NO_WINDOW: u32 = 0x0800_0000;
        cmd.creation_flags(CREATE_NO_WINDOW);
    }
    cmd
}

/// Läuft ein Prozess mit dieser ID noch?
fn process_alive(pid: u32) -> bool {
    if cfg!(windows) {
        hidden(Command::new("tasklist").args(["/FI", &format!("PID eq {}", pid), "/NH", "/FO", "CSV"]))
            .output()
            .map(|o| String::from_utf8_lossy(&o.stdout).contains(&format!("\"{}\"", pid)))
            .unwrap_or(false)
    } else {
        Command::new("kill").args(["-0", &pid.to_string()]).stderr(Stdio::null()).status().map(|s| s.success()).unwrap_or(false)
    }
}

/// Prozess-ID des Editors, der das Projekt offen hat. Steht in der session.json des Plugins.
pub fn running_editor(project_dir: &Path) -> Option<u32> {
    let text = read_text(&project_dir.join("Saved").join("BaseClassStudio").join("session.json"))?;
    let pid = serde_json::from_str::<serde_json::Value>(&text).ok()?.get("pid")?.as_u64()? as u32;
    (pid > 0 && process_alive(pid)).then_some(pid)
}

/// Argumente für UnrealBuildTool. Gleich wie in scripts/lib/unreal.mjs.
pub fn step_args(step: Step, project: &Project, config: &str) -> Result<Vec<String>, String> {
    let file = project.file.to_string_lossy().to_string();
    match step {
        Step::ProjectFiles => Ok(vec!["-projectfiles".into(), format!("-project={}", file), "-game".into(), "-progress".into()]),
        Step::Build => {
            let target = project.editor_target.clone().ok_or("Das Projekt hat keinen C++-Code, es gibt nichts zu bauen.")?;
            Ok(vec![target, PLATFORM.target.into(), config.into(), format!("-Project={}", file), "-WaitMutex".into(), "-NoHotReloadFromIDE".into()])
        }
    }
}

#[derive(Debug, Clone, Copy, Deserialize, PartialEq)]
#[serde(rename_all = "lowercase")]
pub enum Step {
    #[serde(rename = "projectfiles")]
    ProjectFiles,
    Build,
}

fn script_command(script: &Path) -> Command {
    if script.extension().map(|e| e.eq_ignore_ascii_case("sh")).unwrap_or(false) {
        // Über bash, damit es auch ohne Ausführungsrecht klappt.
        let mut cmd = Command::new("bash");
        cmd.arg(script);
        cmd
    } else {
        // Rust startet .bat-Dateien über cmd.exe und maskiert die Argumente dabei sicher.
        Command::new(script)
    }
}

// ---- Tauri-Befehle ----------------------------------------------------------------------------------

/// Läuft gerade ein Build? Dann steht hier die Prozess-ID zum Abbrechen.
#[derive(Default)]
pub struct Running(Mutex<Option<u32>>);

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
pub struct UnrealInfo {
    project: Project,
    platform: &'static str,
    engine_dir: Option<PathBuf>,
    /// Warum die Engine fehlt.
    engine_error: Option<String>,
    editor_running: Option<u32>,
    log_dir: PathBuf,
}

fn log_dir(project: &Project) -> PathBuf {
    project.dir.join("Saved").join("BaseClassStudio").join("Logs")
}

#[tauri::command]
pub fn unreal_info(project: String, engine_dir: Option<String>) -> Result<UnrealInfo, String> {
    let project = find_project(&project)?;
    let engine = find_engine(engine_dir.as_deref(), &project.engine_association);
    Ok(UnrealInfo {
        platform: PLATFORM.name,
        engine_dir: engine.as_ref().ok().map(|e| e.dir.clone()),
        engine_error: engine.err(),
        editor_running: running_editor(&project.dir),
        log_dir: log_dir(&project),
        project,
    })
}

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
pub struct RunResult {
    code: i32,
    log_file: PathBuf,
    cancelled: bool,
}

/// Erzeugt Projektdateien oder baut. Jede Zeile der Ausgabe geht sofort an die Oberfläche und ins Log.
#[tauri::command]
pub async fn unreal_run(
    project: String,
    engine_dir: Option<String>,
    step: Step,
    config: Option<String>,
    on_line: Channel<String>,
    running: tauri::State<'_, Arc<Running>>,
) -> Result<RunResult, String> {
    let project = find_project(&project)?;
    let engine = find_engine(engine_dir.as_deref(), &project.engine_association)?;
    let args = step_args(step, &project, config.as_deref().unwrap_or("Development"))?;
    let log_file = log_dir(&project).join(if step == Step::Build { "build.log" } else { "projectfiles.log" });
    let running = Arc::clone(&running);
    tauri::async_runtime::spawn_blocking(move || run_logged(&engine.build_script, &args, &log_file, &running, |line| {
        let _ = on_line.send(line.to_string());
    }))
    .await
    .map_err(|e| e.to_string())?
}

/// Startet das Skript, reicht jede Zeile weiter und schreibt sie ins Log.
fn run_logged(script: &Path, args: &[String], log_file: &Path, running: &Running, on_line: impl Fn(&str) + Send + Sync) -> Result<RunResult, String> {
    {
        let guard = running.0.lock().unwrap();
        if guard.is_some() {
            return Err("Es läuft schon ein Build.".into());
        }
    }
    if let Some(parent) = log_file.parent() {
        std::fs::create_dir_all(parent).map_err(|e| format!("{} lässt sich nicht anlegen: {}", parent.display(), e))?;
    }
    let log = Arc::new(Mutex::new(std::fs::File::create(log_file).map_err(|e| format!("{}: {}", log_file.display(), e))?));
    let mut cmd = script_command(script);
    cmd.args(args).stdin(Stdio::null()).stdout(Stdio::piped()).stderr(Stdio::piped());
    if let Some(dir) = script.parent() {
        cmd.current_dir(dir);
    }
    #[cfg(unix)]
    {
        // Eigene Prozessgruppe: Abbrechen beendet auch dotnet und den Compiler darunter.
        use std::os::unix::process::CommandExt;
        cmd.process_group(0);
    }
    let mut child = hidden(&mut cmd).spawn().map_err(|e| format!("{} ließ sich nicht starten: {}", script.display(), e))?;
    *running.0.lock().unwrap() = Some(child.id());

    let on_line = Arc::new(on_line);
    let pipe = |stream: Box<dyn Read + Send>| {
        let log = Arc::clone(&log);
        let on_line = Arc::clone(&on_line);
        move || {
            let mut reader = BufReader::new(stream);
            let mut buf = Vec::new();
            // Zeilen als Bytes lesen: MSVC schreibt unter Windows in der Codepage der Konsole, nicht in UTF-8.
            while reader.read_until(b'\n', &mut buf).map(|n| n > 0).unwrap_or(false) {
                let line = String::from_utf8_lossy(&buf);
                let line = line.trim_end_matches(['\r', '\n']);
                let _ = writeln!(log.lock().unwrap(), "{}", line);
                on_line(line);
                buf.clear();
            }
        }
    };
    let stdout: Box<dyn Read + Send> = Box::new(child.stdout.take().unwrap());
    let stderr: Box<dyn Read + Send> = Box::new(child.stderr.take().unwrap());
    std::thread::scope(|s| {
        s.spawn(pipe(stdout));
        s.spawn(pipe(stderr));
    });
    let status = child.wait().map_err(|e| e.to_string());
    let cancelled = running.0.lock().unwrap().take().is_none();
    let status = status?;
    Ok(RunResult { code: status.code().unwrap_or(1), log_file: log_file.to_path_buf(), cancelled })
}

/// Bricht den laufenden Build ab, mit allen Prozessen darunter.
#[tauri::command]
pub fn unreal_cancel(running: tauri::State<'_, Arc<Running>>) -> bool {
    let Some(pid) = running.0.lock().unwrap().take() else { return false };
    if cfg!(windows) {
        let _ = hidden(Command::new("taskkill").args(["/T", "/F", "/PID", &pid.to_string()])).status();
    } else {
        let _ = Command::new("kill").args(["-TERM", &format!("-{}", pid)]).status();
    }
    true
}

/// Startet den Editor mit dem Projekt. Er läuft weiter, wenn die App endet.
#[tauri::command]
pub fn unreal_start_editor(project: String, engine_dir: Option<String>) -> Result<u32, String> {
    let project = find_project(&project)?;
    if let Some(pid) = running_editor(&project.dir) {
        return Ok(pid);
    }
    let engine = find_engine(engine_dir.as_deref(), &project.engine_association)?;
    if !engine.editor.is_file() {
        return Err(format!("Editor nicht gefunden: {}", engine.editor.display()));
    }
    let mut cmd = Command::new(&engine.editor);
    cmd.arg(&project.file).stdin(Stdio::null()).stdout(Stdio::null()).stderr(Stdio::null());
    #[cfg(unix)]
    {
        use std::os::unix::process::CommandExt;
        cmd.process_group(0);
    }
    let child = cmd.spawn().map_err(|e| format!("Der Editor ließ sich nicht starten: {}", e))?;
    Ok(child.id())
}

/// Projekt, mit dem die App gestartet wurde (`--project <Pfad>`), zum Beispiel vom Plugin aus (FR-E07).
pub fn project_from_args(args: &[String]) -> Option<String> {
    let at = args.iter().position(|a| a == "--project")?;
    args.get(at + 1).filter(|p| !p.is_empty()).cloned()
}

/// Ansicht, die beim Start gleich offen sein soll (`--view world`: Weltkarte), vom Plugin aus.
pub fn view_from_args(args: &[String]) -> Option<String> {
    let at = args.iter().position(|a| a == "--view")?;
    args.get(at + 1).filter(|v| !v.is_empty()).cloned()
}

#[cfg(test)]
mod tests {
    use super::*;

    fn temp(name: &str) -> PathBuf {
        let dir = std::env::temp_dir().join(format!("bcs-unreal-test-{}-{}", name, std::process::id()));
        let _ = std::fs::remove_dir_all(&dir);
        std::fs::create_dir_all(&dir).unwrap();
        dir
    }

    fn put(path: &Path, content: &str) {
        std::fs::create_dir_all(path.parent().unwrap()).unwrap();
        std::fs::write(path, content).unwrap();
    }

    #[test]
    fn liest_engine_listen() {
        let launcher = parse_launcher_installed("\u{feff}{\"InstallationList\":[{\"InstallLocation\":\"D:\\\\UE_5.8\",\"AppName\":\"UE_5.8\"},{\"InstallLocation\":\"x\",\"AppName\":\"Fortnite\"}]}");
        assert_eq!(launcher.len(), 1);
        assert_eq!(launcher["5.8"], "D:\\UE_5.8");
        assert!(parse_launcher_installed("kaputt").is_empty());

        let ini = parse_install_ini("[Other]\nA=B\n[Installations]\n{abc-1}=/Users/me/UE\r\n");
        assert_eq!(ini.len(), 1);
        assert_eq!(ini["{ABC-1}"], "/Users/me/UE");

        let reg = parse_reg_query("\r\nHKEY_CURRENT_USER\\Software\\Epic Games\\Unreal Engine\\Builds\r\n    {AB-12}    REG_SZ    D:/Source/UnrealEngine\r\n");
        assert_eq!(reg["{AB-12}"], "D:/Source/UnrealEngine");
    }

    #[test]
    fn findet_projekt_und_target() {
        let dir = temp("projekt").join("Ship");
        put(&dir.join("Ship.uproject"), "\u{feff}{\"EngineAssociation\":\"5.8\"}");
        let p = find_project(dir.to_str().unwrap()).unwrap();
        assert_eq!(p.name, "Ship");
        assert_eq!(p.engine_association, "5.8");
        assert_eq!(p.editor_target, None);
        assert!(step_args(Step::Build, &p, "Development").is_err());

        put(&dir.join("Source").join("ShipDevEditor.Target.cs"), "");
        assert_eq!(editor_target(&dir, "Ship").as_deref(), Some("ShipDevEditor"));
        put(&dir.join("Source").join("ShipEditor.Target.cs"), "");
        let p = find_project(dir.join("Ship.uproject").to_str().unwrap()).unwrap();
        assert_eq!(p.editor_target.as_deref(), Some("ShipEditor"));
        let args = step_args(Step::Build, &p, "Development").unwrap();
        assert_eq!(args[0], "ShipEditor");
        assert_eq!(args[1], PLATFORM.target);
        assert!(args.iter().any(|a| a.starts_with("-Project=")));

        assert!(find_project(dir.join("fehlt").to_str().unwrap()).unwrap_err().contains("nicht gefunden"));
        let _ = std::fs::remove_dir_all(dir.parent().unwrap());
    }

    #[test]
    fn engine_aus_einstellung_sonst_verstaendlicher_fehler() {
        let dir = temp("engine");
        put(&join_all(&dir, PLATFORM.build), "");
        let e = find_engine(Some(dir.to_str().unwrap()), "{GUID}").unwrap();
        assert_eq!(e.dir, dir);
        let err = find_engine(Some(dir.join("fehlt").to_str().unwrap()), "{GUID-FEHLT}").unwrap_err();
        assert!(err.contains("nicht gefunden"), "{}", err);
        let _ = std::fs::remove_dir_all(&dir);
    }

    #[test]
    fn kein_editor_ohne_sitzung() {
        let dir = temp("sitzung");
        assert_eq!(running_editor(&dir), None);
        // Eigene Prozess-ID: läuft sicher.
        put(&dir.join("Saved/BaseClassStudio/session.json"), &format!("{{\"pid\": {}}}", std::process::id()));
        assert_eq!(running_editor(&dir), Some(std::process::id()));
        let _ = std::fs::remove_dir_all(&dir);
    }

    #[test]
    fn projekt_aus_den_startargumenten() {
        let args: Vec<String> = ["app", "--project", "C:\\P\\Ship.uproject"].iter().map(|s| s.to_string()).collect();
        assert_eq!(project_from_args(&args).as_deref(), Some("C:\\P\\Ship.uproject"));
        assert_eq!(project_from_args(&["app".to_string()]), None);
    }

    #[test]
    fn ansicht_aus_den_startargumenten() {
        let args: Vec<String> = ["app", "--project", "C:\\P\\Ship.uproject", "--view", "world"].iter().map(|s| s.to_string()).collect();
        assert_eq!(view_from_args(&args).as_deref(), Some("world"));
        assert_eq!(view_from_args(&args[..3]), None);
    }

    #[cfg(unix)]
    #[test]
    fn build_reicht_zeilen_weiter_und_schreibt_log() {
        let dir = temp("run");
        let script = dir.join("Build.sh");
        put(&script, "echo eins\necho 'zwei: error: x' >&2\nexit 3\n");
        let lines = Mutex::new(Vec::new());
        let running = Running::default();
        let log = dir.join("Logs").join("build.log");
        let r = run_logged(&script, &[], &log, &running, |l| lines.lock().unwrap().push(l.to_string())).unwrap();
        assert_eq!(r.code, 3);
        assert!(!r.cancelled);
        let mut got = lines.into_inner().unwrap();
        got.sort();
        assert_eq!(got, vec!["eins".to_string(), "zwei: error: x".to_string()]);
        assert!(std::fs::read_to_string(&log).unwrap().contains("eins"));
        assert!(running.0.lock().unwrap().is_none());
        let _ = std::fs::remove_dir_all(&dir);
    }
}
