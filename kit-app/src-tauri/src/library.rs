//! Die Bibliothek der Bausätze. Sie liegt neben dem, was Unreal einliest, damit nichts ungefragt ins Spiel kommt:
//!
//!   <projekt>/BuildingLibrary/<Bausatz>/   Arbeitsstand: kit.json, modules.bin, textures, variants.json
//!   <projekt>/BuildingKits/<Bausatz>/      Übergabe an Unreal, liest kits.py von BcsLivingWorld
//!
//! Beide Ordner haben dieselben Dateien, wie sie blender/bcs_building_kit/export.py schreibt. Ein Bausatz, der nur in
//! BuildingKits liegt, erscheint auch. Die erste Änderung kopiert ihn in die Bibliothek.

use serde::{Deserialize, Serialize};
use serde_json::Value;
use std::collections::HashMap;
use std::path::{Path, PathBuf};
use std::sync::Mutex;
use std::time::{SystemTime, UNIX_EPOCH};

pub const LIBRARY: &str = "BuildingLibrary";
const UNREAL: &str = "BuildingKits";
const HOUSES: &str = "Houses";
const TRASH: &str = ".trash";
const VARIANTS: &str = "variants.json";

#[derive(Serialize, Deserialize, Clone, Debug, PartialEq)]
pub struct Variant {
    id: String,
    name: String,
    wide: u32,
    deep: u32,
    floors: u32,
    kind: String,
    seed: u32,
}

#[derive(Serialize, Debug)]
pub struct Entry {
    id: String,
    kind: &'static str,
    text: String,
    variants: Vec<Variant>,
    unreal: &'static str,
    stamp: String,
    changed: u64,
}

/// Prüfsummen, damit nicht bei jedem Blick alle Dateien gelesen werden: Pfad → (Größe, Zeit, Summe).
#[derive(Default)]
pub struct Known(Mutex<HashMap<PathBuf, (u64, u64, u64)>>);

fn millis(path: &Path) -> u64 {
    path.metadata().and_then(|m| m.modified()).ok().and_then(|t| t.duration_since(UNIX_EPOCH).ok()).map(|d| d.as_millis() as u64).unwrap_or(0)
}

impl Known {
    /// FNV-1a über den Inhalt.
    fn sum(&self, path: &Path) -> u64 {
        let size = path.metadata().map(|m| m.len()).unwrap_or(0);
        let time = millis(path);
        let mut known = self.0.lock().unwrap();
        if let Some((s, t, sum)) = known.get(path) {
            if (*s, *t) == (size, time) {
                return *sum;
            }
        }
        let sum = std::fs::read(path).unwrap_or_default().iter().fold(0xcbf2_9ce4_8422_2325u64, |h, b| (h ^ u64::from(*b)).wrapping_mul(0x0100_0000_01b3));
        known.insert(path.to_path_buf(), (size, time, sum));
        sum
    }

    /// Module und Texturen eines Bausatzes.
    fn stamp(&self, folder: &Path) -> String {
        let mut files = vec![folder.join("modules.bin")];
        if let Ok(textures) = std::fs::read_dir(folder.join("textures")) {
            files.extend(textures.filter_map(|f| f.ok().map(|f| f.path())).filter(|p| p.is_file()));
        }
        files.sort();
        let all = files.iter().fold(files.len() as u64, |h, file| h.rotate_left(7) ^ self.sum(file).wrapping_mul(31));
        format!("{:016x}", all)
    }
}

/// Nur Namen, die Blender und Unreal auch vergeben: kein Weg aus dem Ordner heraus.
fn is_name(name: &str) -> bool {
    !name.is_empty() && name.len() <= 80 && name.chars().all(|c| c.is_ascii_alphanumeric() || c == '_')
}

fn split(id: &str) -> Result<(bool, &str), String> {
    let (single, name) = match id.strip_prefix("Houses/") {
        Some(name) => (true, name),
        None => (false, id),
    };
    if is_name(name) && (single || !(name.eq_ignore_ascii_case(HOUSES) || name.eq_ignore_ascii_case("Templates"))) {
        Ok((single, name))
    } else {
        Err(format!("Ungültiger Name: {}", id))
    }
}

fn folder(project: &str, place: &str, id: &str) -> Result<PathBuf, String> {
    let (single, name) = split(id)?;
    let base = Path::new(project).join(place);
    Ok(if single { base.join(HOUSES).join(name) } else { base.join(name) })
}

fn marker(id: &str) -> &'static str {
    if id.starts_with("Houses/") { "house.json" } else { "kit.json" }
}

/// Wo ein Bausatz gerade liegt: der Arbeitsstand, sonst das, was Unreal hat.
fn find(project: &str, id: &str) -> Result<PathBuf, String> {
    for place in [LIBRARY, UNREAL] {
        let dir = folder(project, place, id)?;
        if dir.join(marker(id)).is_file() {
            return Ok(dir);
        }
    }
    Err(format!("Den Bausatz {} gibt es nicht mehr.", id))
}

fn problem(path: &Path) -> impl Fn(std::io::Error) -> String + '_ {
    move |e| format!("{}: {}", path.display(), e)
}

/// Schreibt daneben und tauscht dann, damit nie jemand eine halbe Datei liest.
fn write_whole(path: &Path, data: &[u8]) -> Result<(), String> {
    if let Some(dir) = path.parent() {
        std::fs::create_dir_all(dir).map_err(problem(dir))?;
    }
    let mut part = path.as_os_str().to_owned();
    part.push(".part");
    std::fs::write(&part, data).map_err(problem(path))?;
    std::fs::rename(&part, path).map_err(problem(path))
}

/// Kopiert Module und Texturen und zuletzt die Datei, auf die der Editor wartet. `text` ersetzt ihren Inhalt.
fn copy_kit(from: &Path, to: &Path, marker: &str, text: Option<&str>) -> Result<(), String> {
    let whole = match text {
        Some(text) => text.as_bytes().to_vec(),
        None => std::fs::read(from.join(marker)).map_err(problem(from))?,
    };
    std::fs::create_dir_all(to).map_err(problem(to))?;
    let old = to.join(marker);
    if old.exists() {
        std::fs::remove_file(&old).map_err(problem(&old))?;
    }
    let textures = to.join("textures");
    if textures.is_dir() {
        std::fs::remove_dir_all(&textures).map_err(problem(&textures))?;
    }
    write_whole(&to.join("modules.bin"), &std::fs::read(from.join("modules.bin")).map_err(problem(from))?)?;
    if let Ok(files) = std::fs::read_dir(from.join("textures")) {
        for file in files.filter_map(|f| f.ok().map(|f| f.path())).filter(|p| p.is_file()) {
            std::fs::create_dir_all(&textures).map_err(problem(&textures))?;
            std::fs::copy(&file, textures.join(file.file_name().unwrap_or_default())).map_err(problem(&file))?;
        }
    }
    write_whole(&old, &whole)
}

/// Der Ordner in der Bibliothek. Liegt der Bausatz erst in Unreal, kommt vorher eine Kopie hierher.
pub fn own(project: &str, id: &str) -> Result<PathBuf, String> {
    let to = folder(project, LIBRARY, id)?;
    let from = find(project, id)?;
    if from != to {
        copy_kit(&from, &to, marker(id), None)?;
    }
    Ok(to)
}

fn read_variants(folder: &Path) -> Vec<Variant> {
    std::fs::read_to_string(folder.join(VARIANTS)).ok().and_then(|text| serde_json::from_str(&text).ok()).unwrap_or_default()
}

/// Dieselben Einstellungen? Blender und die App schreiben Zahlen und Leerzeichen verschieden.
fn same_text(a: &Value, b: &Value) -> bool {
    match (a, b) {
        (Value::Number(x), Value::Number(y)) => (x.as_f64().unwrap_or(0.0) - y.as_f64().unwrap_or(0.0)).abs() < 1e-6,
        (Value::Array(x), Value::Array(y)) => x.len() == y.len() && x.iter().zip(y).all(|(x, y)| same_text(x, y)),
        (Value::Object(x), Value::Object(y)) => x.len() == y.len() && x.iter().all(|(key, x)| y.get(key).is_some_and(|y| same_text(x, y))),
        _ => a == b,
    }
}

fn list(project: &str, known: &Known) -> Result<Vec<Entry>, String> {
    if !Path::new(project).is_dir() {
        return Err(format!("Den Ordner {} gibt es nicht.", project));
    }
    let mut ids: Vec<String> = Vec::new();
    for place in [LIBRARY, UNREAL] {
        for before in ["", "Houses/"] {
            let dir = Path::new(project).join(place).join(before);
            for name in std::fs::read_dir(dir).into_iter().flatten().filter_map(|f| f.ok()).map(|f| f.file_name().to_string_lossy().to_string()) {
                let id = format!("{}{}", before, name);
                if split(&id).is_ok() && !ids.contains(&id) {
                    ids.push(id);
                }
            }
        }
    }
    ids.sort_by_key(|id| id.to_lowercase());
    let mut found = Vec::new();
    for id in ids {
        // Ohne diese Datei wird gerade geschrieben
        let Ok(dir) = find(project, &id) else { continue };
        let Ok(text) = std::fs::read_to_string(dir.join(marker(&id))) else { continue };
        let Ok(json) = serde_json::from_str::<Value>(&text) else { continue };
        let stamp = known.stamp(&dir);
        let sent = folder(project, UNREAL, &id)?;
        let unreal = match std::fs::read_to_string(sent.join(marker(&id))).ok().and_then(|text| serde_json::from_str::<Value>(&text).ok()) {
            None => "missing",
            Some(_) if sent == dir => "same",
            Some(there) if same_text(&there, &json) && known.stamp(&sent) == stamp => "same",
            Some(_) => "different",
        };
        found.push(Entry { kind: if id.starts_with("Houses/") { "house" } else { "kit" }, variants: read_variants(&dir), changed: millis(&dir.join(marker(&id))), id, text, unreal, stamp });
    }
    Ok(found)
}

fn free_name(project: &str, name: &str) -> Result<String, String> {
    split(name)?;
    let taken = |name: &str| [LIBRARY, UNREAL].iter().any(|place| Path::new(project).join(place).join(name).exists());
    let mut free = name.to_string();
    let mut number = 2;
    while taken(&free) {
        free = format!("{}_{}", name, number);
        number += 1;
    }
    Ok(free)
}

fn renamed(text: &str, name: &str) -> Result<String, String> {
    let mut json: Value = serde_json::from_str(text).map_err(|e| e.to_string())?;
    json["name"] = Value::from(name);
    serde_json::to_string_pretty(&json).map_err(|e| e.to_string())
}

fn save_kit(project: &str, id: &str, text: &str) -> Result<(), String> {
    let new: Value = serde_json::from_str(text).map_err(|e| e.to_string())?;
    let file = own(project, id)?.join(marker(id));
    // Module und Materialien gehören Blender: Hat es gerade welche übergeben, dürfen die Regler sie nicht zurücksetzen
    let mut json: Value = std::fs::read_to_string(&file).ok().and_then(|text| serde_json::from_str(&text).ok()).unwrap_or(Value::Null);
    let (Some(kept), Some(new)) = (json.as_object_mut(), new.as_object()) else { return Err("Kein Bausatz.".into()) };
    for (key, value) in new {
        if !matches!(key.as_str(), "format" | "name" | "modules" | "materials") {
            kept.insert(key.clone(), value.clone());
        }
    }
    write_whole(&file, serde_json::to_string_pretty(&json).map_err(|e| e.to_string())?.as_bytes())
}

/// Aus Unreal kommt ein Bausatz nur mit weg, damit er nicht gleich wieder erscheint. Das Asset im Projekt bleibt.
fn remove(project: &str, id: &str) -> Result<(), String> {
    find(project, id)?;
    let now = SystemTime::now().duration_since(UNIX_EPOCH).map(|d| d.as_millis()).unwrap_or(0);
    for place in [LIBRARY, UNREAL] {
        let dir = folder(project, place, id)?;
        if dir.is_dir() {
            let to = Path::new(project).join(LIBRARY).join(TRASH).join(format!("{}-{}-{}", id.replace('/', "_"), place, now));
            std::fs::create_dir_all(to.parent().unwrap()).map_err(problem(&to))?;
            std::fs::rename(&dir, &to).map_err(problem(&dir))?;
        }
    }
    Ok(())
}

// ---- Tauri-Befehle ----------------------------------------------------------------------------------

#[tauri::command(async)]
pub fn library_list(project: String, known: tauri::State<'_, Known>) -> Result<Vec<Entry>, String> {
    list(&project, &known)
}

#[tauri::command(async)]
pub fn library_modules(project: String, id: String) -> Result<tauri::ipc::Response, String> {
    let file = find(&project, &id)?.join("modules.bin");
    Ok(tauri::ipc::Response::new(std::fs::read(&file).map_err(problem(&file))?))
}

#[tauri::command(async)]
pub fn library_texture(project: String, id: String, name: String) -> Result<tauri::ipc::Response, String> {
    if !name.strip_suffix(".png").is_some_and(is_name) {
        return Err(format!("Ungültiger Name: {}", name));
    }
    let file = find(&project, &id)?.join("textures").join(name);
    Ok(tauri::ipc::Response::new(std::fs::read(&file).map_err(problem(&file))?))
}

#[tauri::command(async)]
pub fn library_save_kit(project: String, id: String, text: String) -> Result<(), String> {
    save_kit(&project, &id, &text)
}

#[tauri::command(async)]
pub fn library_save_variants(project: String, id: String, variants: Vec<Variant>) -> Result<(), String> {
    write_whole(&own(&project, &id)?.join(VARIANTS), serde_json::to_string_pretty(&variants).map_err(|e| e.to_string())?.as_bytes())
}

#[tauri::command(async)]
pub fn library_copy(project: String, id: String, name: String) -> Result<String, String> {
    let from = find(&project, &id)?;
    let name = free_name(&project, &name)?;
    let to = folder(&project, LIBRARY, &name)?;
    let text = std::fs::read_to_string(from.join(marker(&id))).map_err(problem(&from))?;
    copy_kit(&from, &to, "kit.json", Some(&renamed(&text, &name)?))?;
    let variants = read_variants(&from);
    if !variants.is_empty() {
        library_save_variants(project, name.clone(), variants)?;
    }
    Ok(name)
}

/// Die Vorlage eines echten Hauses für Blender. Eine, die das Spiel geschrieben hat, bleibt: Sie passt genau zur Karte des Projekts.
pub fn put_template(project: &str, house: &str, text: &str) -> Result<(), String> {
    if !is_name(house) {
        return Err(format!("Ungültiger Name: {}", house));
    }
    let file = Path::new(project).join(UNREAL).join("Templates").join(format!("{}.json", house));
    if file.is_file() { Ok(()) } else { write_whole(&file, text.as_bytes()) }
}

/// Ein eigener Bausatz aus eingebauten Teilen. Die Dateien bringt die Oberfläche mit.
#[tauri::command(async)]
pub fn library_create(project: String, name: String, text: String, modules: Vec<u8>) -> Result<String, String> {
    let name = free_name(&project, &name)?;
    let to = folder(&project, LIBRARY, &name)?;
    write_whole(&to.join("modules.bin"), &modules)?;
    write_whole(&to.join("kit.json"), renamed(&text, &name)?.as_bytes())?;
    Ok(name)
}

#[tauri::command(async)]
pub fn library_remove(project: String, id: String) -> Result<(), String> {
    remove(&project, &id)
}

#[tauri::command(async)]
pub fn library_to_unreal(project: String, id: String) -> Result<(), String> {
    let from = own(&project, &id)?;
    copy_kit(&from, &folder(&project, UNREAL, &id)?, marker(&id), None)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn project(name: &str) -> String {
        let dir = std::env::temp_dir().join(format!("bcs-kits-{}-{}", name, std::process::id()));
        let _ = std::fs::remove_dir_all(&dir);
        std::fs::create_dir_all(&dir).unwrap();
        dir.to_string_lossy().to_string()
    }
    fn put(project: &str, place: &str, id: &str, share: f64, modules: &[u8]) {
        let dir = folder(project, place, id).unwrap();
        write_whole(&dir.join("modules.bin"), modules).unwrap();
        write_whole(&dir.join("textures").join("Putz.png"), b"png").unwrap();
        write_whole(&dir.join(marker(id)), format!("{{\"format\":1,\"name\":\"{}\",\"share\":{},\"modules\":[\"Wall_A\"]}}", id, share).as_bytes()).unwrap();
    }
    fn only(project: &str) -> Entry {
        let mut all = list(project, &Known::default()).unwrap();
        assert_eq!(all.len(), 1, "{:?}", all);
        all.remove(0)
    }

    #[test]
    fn von_der_uebergabe_bis_zum_naechsten_stand() {
        let p = project("weg");
        put(&p, UNREAL, "Speicher", 1.0, b"alt");
        assert_eq!(only(&p).unreal, "same");
        // Die erste Änderung holt eine Kopie, Unreal behält seinen Stand
        save_kit(&p, "Speicher", "{\"share\":0.5,\"modules\":[]}").unwrap();
        let entry = only(&p);
        assert_eq!(entry.unreal, "different");
        assert!(entry.text.contains("0.5") && entry.text.contains("Wall_A"), "{}", entry.text);
        assert!(std::fs::read_to_string(folder(&p, UNREAL, "Speicher").unwrap().join("kit.json")).unwrap().contains(":1,"));
        library_to_unreal(p.clone(), "Speicher".into()).unwrap();
        assert_eq!(only(&p).unreal, "same");
        // Neue Module aus Blender haben einen neuen Stempel
        let before = only(&p).stamp;
        put(&p, LIBRARY, "Speicher", 0.5, b"neu");
        let entry = only(&p);
        assert_ne!(entry.stamp, before);
        assert_eq!(entry.unreal, "different");
        std::fs::remove_dir_all(&p).unwrap();
    }

    #[test]
    fn kopie_varianten_und_papierkorb() {
        let p = project("kopie");
        put(&p, LIBRARY, "Speicher", 1.0, b"a");
        let variant = Variant { id: "v1".into(), name: "Klein".into(), wide: 2, deep: 2, floors: 3, kind: "Home".into(), seed: 4 };
        library_save_variants(p.clone(), "Speicher".into(), vec![variant.clone()]).unwrap();
        assert_eq!(library_copy(p.clone(), "Speicher".into(), "Speicher".into()).unwrap(), "Speicher_2");
        let all = list(&p, &Known::default()).unwrap();
        assert_eq!(all[1].variants, vec![variant]);
        assert!(all[1].text.contains("Speicher_2") && all[1].unreal == "missing");
        remove(&p, "Speicher").unwrap();
        assert_eq!(only(&p).id, "Speicher_2");
        assert_eq!(std::fs::read_dir(Path::new(&p).join(LIBRARY).join(TRASH)).unwrap().count(), 1);
        std::fs::remove_dir_all(&p).unwrap();
    }

    #[test]
    fn vorlage_aus_dem_spiel_bleibt() {
        let p = project("vorlage");
        put_template(&p, "HH_1", "a").unwrap();
        put_template(&p, "HH_1", "b").unwrap();
        assert_eq!(std::fs::read_to_string(Path::new(&p).join(UNREAL).join("Templates").join("HH_1.json")).unwrap(), "a");
        assert!(put_template(&p, "../HH_1", "a").is_err());
        assert!(list(&p, &Known::default()).unwrap().is_empty());
        std::fs::remove_dir_all(&p).unwrap();
    }

    #[test]
    fn einzelne_haeuser_und_ungueltige_namen() {
        let p = project("haus");
        put(&p, UNREAL, "Houses/HH_1", 1.0, b"a");
        assert_eq!(only(&p).kind, "house");
        for id in ["../weg", "Houses/../x", "Houses", "", "a b", "Templates"] {
            assert!(folder(&p, LIBRARY, id).is_err(), "{}", id);
        }
        std::fs::remove_dir_all(&p).unwrap();
    }
}
