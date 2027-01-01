/** Module löschen, ein Geschoss eigens gestalten und der Überstand des Dachs: alles, was ohne Blender geht. */
import { useMemo, useState } from 'react';
import { nameOf } from './App.js';
import { backend, listBuiltins, builtinModules, type Entry } from './backend.js';
import { addOverhangs, floorModules, ownFloor, parseKit, removeModules, SURFACE_SLOT, type KitFiles, type KitText, type PaintUse } from './kitFile.js';
import { findMissing, has } from './layout.js';
import { choose, chosen, describeSlot, MATERIAL_ID, materialName, newMaterial } from './paint.js';
import { moduleLabel, SLOT, slotOf, type Floor } from './rules.js';
import type { Loaded } from './scene.js';
import { EXTRA } from './structure.js';

/** Ändert den Stand auf der Platte, nicht den hier gezeigten: Blender kann inzwischen etwas übergeben haben. */
export async function changeModules(project: string, id: string, work: (files: KitFiles) => KitFiles | Promise<KitFiles>): Promise<void> {
  const entry = (await backend.list(project)).find((one) => one.id === id);
  if (!entry) throw new Error(`${id} gibt es nicht mehr.`);
  await backend.saveModules(project, id, await work({ text: parseKit(entry.text), modules: await backend.modules(project, id) }));
}

/** Was nach dem Löschen an diesem Platz steht, in einem Satz. */
export function afterRemoval(kit: KitText, module: string): string {
  const slot = SLOT.get(slotOf(module))!;
  const rest = { ...kit, modules: kit.modules.filter((name) => name !== module) };
  const missing = findMissing(rest);
  if (has(rest, slot.id)) return 'Die anderen Module für diesen Platz bleiben.';
  if (missing.length > findMissing(kit).length) return `Ohne dieses Modul baut das Spiel nichts aus dem Bausatz, es fehlt dann: ${missing.join(', ')}.`;
  if (slot.id === EXTRA) return 'Im Hafen kommt dann nichts mehr dazu.';
  if (kit.type === 'structure') return 'Das Spiel nimmt dort wieder das eingebaute Bauwerk.';
  const instead = slot.stand_in?.find((id) => has(rest, id));
  if (instead) return `An seiner Stelle steht dann: ${SLOT.get(instead)!.label}.`;
  if (slot.group === 'roof' || slot.group === 'roof_end') return `Häuser mit ${slot.deep} Modulen Tiefe baut das Spiel dann nicht mehr.`;
  return 'Der Platz bleibt dann leer.';
}

function Ask({ label, text, yes, busy, onYes }: { label: string; text: string; yes: string; busy: boolean; onYes: () => void }) {
  const [asked, setAsked] = useState(false);
  if (!asked) return <button className="small danger" disabled={busy} onClick={() => setAsked(true)}>{label}</button>;
  return (
    <div className="ask">
      <p>{text} Der jetzige Stand kommt in den Papierkorb der Bibliothek.</p>
      <div className="row"><button className="small danger" disabled={busy} onClick={() => { setAsked(false); onYes(); }}>{yes}</button><button className="small" onClick={() => setAsked(false)}>Behalten</button></div>
    </div>
  );
}

type Change = (work: (files: KitFiles) => KitFiles, done: string) => void;

export function RemoveModule({ kit, module, busy, onChange }: { kit: KitText; module: string; busy: boolean; onChange: Change }) {
  return <Ask key={module} label="Modul löschen" yes="Löschen" busy={busy} text={`${moduleLabel(module)} löschen? ${afterRemoval(kit, module)}`} onYes={() => onChange((files) => removeModules(files, [module]), `${moduleLabel(module)} ist gelöscht.`)} />;
}

const FLOORS: { id: Floor; label: string; /** Diese Plätze gibt es nur dort, also gehören sie dazu. */ also: string[] }[] = [
  { id: 'ground', label: 'Erdgeschoss', also: ['Door', 'Shop'] },
  { id: 'top', label: 'Oberstes Geschoss', also: [] },
];

/** Eigene Module für Erdgeschoss und oberstes Geschoss, dazu eine Farbe für das ganze Geschoss. */
export function Floors({ project, kit, loaded, materials, busy, builtin, onChange, onPaint, onPick, onOpen }: { project: string; kit: KitText; loaded: Loaded | null; materials: Entry[]; busy: boolean; builtin: boolean; onChange: Change; onPaint: (paint: PaintUse[]) => void; onPick: (module: string) => void; onOpen: (id: string) => void }) {
  return (
    <fieldset disabled={builtin || busy}>
      <legend>Geschosse</legend>
      <p className="muted">Ein Geschoss mit eigenen Modulen darf andere Wände, Fenster und Farben haben als der Rest.</p>
      {FLOORS.map(({ id, label, also }) => {
        const own = floorModules(kit, id);
        if (!own.length) return <button key={id} className="small" onClick={() => onChange((files) => ownFloor(files, id), `${label} hat jetzt eigene Module. Sie sehen noch aus wie die anderen.`)}>{label} eigens gestalten</button>;
        return (
          <div key={id} className="floor">
            <h4>{label}</h4>
            <div className="chips">{own.map((name) => <button key={name} type="button" className="chip" onClick={() => onPick(name)}>{moduleLabel(name)}</button>)}</div>
            <FloorPaint project={project} kit={kit} floor={label} modules={[...own, ...kit.modules.filter((name) => also.includes(slotOf(name)))]} loaded={loaded} materials={materials} onPaint={onPaint} onOpen={onOpen} />
            <Ask label="Wieder wie die anderen Geschosse" yes="Module löschen" busy={busy} text={`Die eigenen Module löschen: ${own.map(moduleLabel).join(', ')}?`} onYes={() => onChange((files) => removeModules(files, floorModules(files.text, id)), `${label} sieht wieder aus wie die anderen.`)} />
          </div>
        );
      })}
    </fieldset>
  );
}

/** Ein Material für alle Module des Geschosses auf einmal. */
function FloorPaint({ project, kit, floor, modules, loaded, materials, onPaint, onOpen }: { project: string; kit: KitText; floor: string; modules: string[]; loaded: Loaded | null; materials: Entry[]; onPaint: (paint: PaintUse[]) => void; onOpen: (id: string) => void }) {
  const wearing = (slot: string) => modules.filter((name) => loaded?.slots.get(name)?.includes(slot));
  // Die größte Fläche zuerst, das ist fast immer die Wand
  const slots = useMemo(() => [...new Set(modules.flatMap((name) => loaded?.slots.get(name) ?? []))], [loaded, modules.join()]); // eslint-disable-line react-hooks/exhaustive-deps
  const [slot, setSlot] = useState('');
  const at = slots.includes(slot) ? slot : slots[0];
  if (!at) return null;
  const put = (material: string | null) => onPaint(wearing(at).reduce((uses, name) => choose(uses, name, at, material), kit.paint));
  const worn = [...new Set(wearing(at).map((name) => chosen(kit.paint, name, at)))];
  const now = worn.length === 1 ? worn[0]! : null;
  return (
    <>
      <label className="field"><span>Oberfläche</span><select value={at} onChange={(e) => setSlot(e.target.value)}>{slots.map((one) => <option key={one} value={one}>{calledSlot(one)}</option>)}</select></label>
      <div className="field"><span>Material</span>
        <span className="row">
          <select aria-label={`Material für ${floor}`} value={now === null ? '?' : `=${now}`} onChange={(e) => put(e.target.value === '=' ? '' : e.target.value.slice(1))}>
            {now === null && <option value="?" disabled>Gemischt</option>}
            <option value="=">{at.startsWith(SURFACE_SLOT) ? 'Standard (eingebaut)' : 'Wie in Blender'}</option>
            {now && !materials.some((one) => materialName(one.id) === now) && <option value={`=${now}`}>{now} (fehlt)</option>}
            {materials.map((one) => <option key={one.id} value={`=${materialName(one.id)}`}>{nameOf(one)}</option>)}
          </select>
          {now && <button type="button" className="icon" aria-label={`${now} öffnen`} title="Material öffnen" onClick={() => onOpen(MATERIAL_ID + now)}>›</button>}
        </span>
      </div>
      <PlainColor label={floor} onColor={async (tint) => put(await backend.createMaterial(project, `${kit.name}_${floor === 'Erdgeschoss' ? 'Erdgeschoss' : 'Obergeschoss'}`.slice(0, 40), JSON.stringify({ ...newMaterial(`${floor} ${nameless(kit.name)}`), tint }, null, 1)))} />
    </>
  );
}
const calledSlot = (slot: string) => { const { label, surface } = describeSlot(slot); return surface ? `${label}, ${surface}` : label; };
const nameless = (name: string) => name.replace(/_/g, ' ');

/** Eine glatte Farbe ohne Bilder. Daraus wird ein Material, das sich später wie jedes andere ändern lässt. */
function PlainColor({ label, onColor }: { label: string; onColor: (tint: string) => Promise<void> }) {
  const [tint, setTint] = useState('#d9c9a8');
  const [busy, setBusy] = useState(false);
  return (
    <div className="field"><span>Neue Farbe</span>
      <span className="row"><input type="color" aria-label={`Neue Farbe für ${label}`} value={tint} onChange={(e) => setTint(e.target.value)} />
        <button type="button" className="small" disabled={busy} onClick={() => { setBusy(true); void onColor(tint).finally(() => setBusy(false)); }}>Anwenden</button></span>
    </div>
  );
}

/** Ergänzt Giebel, deren Dach an freien Seiten über die Wand ragt. Liefert den Satz danach. */
export async function addOwnOverhangs(files: KitFiles): Promise<KitFiles & { done: string }> {
  const builtin = (await listBuiltins()).filter((entry) => entry.kind === 'builtin' && parseKit(entry.text).modules.some((name) => name.startsWith('RoofEndOpen')));
  const { short, ...next } = addOverhangs(files, await Promise.all(builtin.map((entry) => builtinModules(entry.id))));
  return { ...next, done: short.length ? `Die Giebel sind ergänzt. ${short.map(moduleLabel).join(', ')} ist zu flach zum Verlängern: Zieh das Dach in Blender über die Wand hinaus.` : 'An Häusern mit einer freien Seite ragt das Dach jetzt über die Wand.' };
}
