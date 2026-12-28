use std::path::Path;

fn main() {
    // Das Blender-Plugin legt scripts/prepare.mjs bereit. Ohne (nur cargo check) bleibt es leer.
    let source = Path::new("resources").join("addon.zip");
    let target = Path::new(&std::env::var("OUT_DIR").unwrap()).join("addon.zip");
    println!("cargo:rerun-if-changed=resources");
    std::fs::write(target, std::fs::read(source).unwrap_or_default()).unwrap();
    tauri_build::build()
}
