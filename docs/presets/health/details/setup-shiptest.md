# ❤️ Lebenspunkte · Setup im ShipTest

← [Lebenspunkte und Schaden](../README.md) · [Beispielprojekt ShipTest](../../_gemeinsam/beispielprojekt-shiptest.md)

**Voraussetzung:** `BP_Ship` mit Meshes aus dem [Beispielprojekt](../../_gemeinsam/beispielprojekt-shiptest.md). Im Beispiel heißt die Klasse `ShipHealthComponent`, der Kurzname ist darum `ShipHealth`.

## 1. Zonen anlegen

| # | Was |
|:-:|---|
| 1 | *Add* > `ShipHealthComponent` |
| 2 | Komponente wählen, **Create Zones From Meshes**. Zonen für `Hull`, `Deck`, `Bridge`, `Console`, `Mast`, `Funnel` entstehen |
| 3 | Zone `Hull`: `bCritical` an. Rumpf zerstört = Schiff tot |
| 4 | optional Stufen eintragen: [Beispiel Rumpf](treffer-und-stufen.md#schadensstufen) |
| 5 | Blueprint kompilieren und speichern |

## 2. Testen

| Befehl | Erwartung |
|---|---|
| `bcs.ShipHealth.Debug 1` | über jedem Mesh Name, Leben, Panzerung, Stufe |
| `bcs.ShipHealth.List` | alle Zonen im Output Log |
| `bcs.ShipHealth.Damage Mast 200` | Mast verliert Leben, mit Stufen wechselt das Mesh |
| `bcs.ShipHealth.Kill Bridge` | Brücke zerstört |
| `bcs.ShipHealth.Kill Hull` | Rumpf kritisch: `OnDeath` |
| `bcs.ShipHealth.Enable 0` | Schaden wird ignoriert |

Mit [Terminal › Setup](../../terminal/details/setup-shiptest.md) zeigt der Live-Status den Schaden auch auf dem Bildschirm.

## Wenn etwas nicht klappt

| Problem | Ursache und Abhilfe |
|---|---|
| Knopf legt keine Zonen an | Meshes sind keine Static Meshes oder hängen nicht am Blueprint |
| Dropdown `MeshComponent` leer | Namen eintippen, er muss dem Komponentennamen entsprechen |
| `bcs.ShipHealth.List` markiert eine Zone | Mesh umbenannt oder gelöscht. Zone neu zuordnen |
| Mesh-Tausch passiert nicht | Mesh nicht *Movable* oder unter einem statischen Mesh |
