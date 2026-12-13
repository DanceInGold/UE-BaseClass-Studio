## Worum geht es?

<!-- Ein bis drei Sätze: was ändert sich und warum. Verknüpfte Issues mit "Closes #123". -->

## Art der Änderung

- [ ] Dokumentation
- [ ] Preset oder Funktionsbaustein
- [ ] Generator
- [ ] App
- [ ] Plugin
- [ ] Protokoll App und Plugin
- [ ] Build, CI, Repo-Einrichtung

## Wie getestet?

<!-- z. B. Unit-Tests, Build-Testmatrix, manuell in UE 5.x mit Preset X -->

## Checkliste

- [ ] Doku unter `docs/` passt noch (Anforderungen, Diagramme, Preset-Katalog)
- [ ] Neue Presets oder Bausteine haben Regeln (erlaubte Grundtypen, benötigt, schließt aus)
- [ ] Neue oder geänderte Presets: Seite unter `docs/presets/<id>/` nach der Doku-Konvention (CONTRIBUTING.md › Doku für Presets) angepasst
- [ ] Erzeugter Code wurde mindestens einmal in Unreal kompiliert, falls betroffen
- [ ] Läuft unter Windows und macOS (CI ist auf allen Systemen grün, keine Shell- oder Pfad-Sonderfälle)
