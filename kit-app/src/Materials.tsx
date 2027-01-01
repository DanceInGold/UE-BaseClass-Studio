/** Eigene Materialien: anlegen, einfärben und auf Module und Gebäude legen. */
import { useEffect, useMemo, useRef, useState, type RefObject } from 'react';
import { nameOf } from './App.js';
import { backend, type Entry } from './backend.js';
import { cleanName, SURFACE_SLOT, type PaintUse } from './kitFile.js';
import { loadEntry, onTextures, singlePart } from './kits.js';
import { StateChip } from './Library.js';
import { CHANNELS, choose, chosen, describeSlot, groupFiles, inMetres, MATERIAL_ID, materialName, newMaterial, parseMaterial, usesOf, type Channel, type MaterialText } from './paint.js';
import { recolor } from './painted.js';
import { moduleLabel } from './rules.js';
import type { Loaded } from './scene.js';
import { Viewer } from './Viewer.js';

type Attempt = <T>(work: () => Promise<T>) => Promise<T | undefined>;

async function readPng(file: File): Promise<Uint8Array> {
  const data = new Uint8Array(await file.arrayBuffer());
  if (![0x89, 0x50, 0x4e, 0x47].every((byte, index) => data[index] === byte)) throw new Error(`${file.name} ist keine PNG-Datei. Bitte in Substance Painter als PNG exportieren.`);
  return data;
}

/** Schreibt Bilder in ein Material. Liefert den neuen Inhalt von material.json. */
async function putTextures(project: string, id: string, text: MaterialText, files: Partial<Record<Channel, File>>): Promise<MaterialText> {
  const read = await Promise.all((Object.entries(files) as [Channel, File][]).map(async ([channel, file]) => [channel, await readPng(file)] as const));
  const textures = { ...text.textures };
  for (const [channel, data] of read) {
    textures[channel] = `${channel}.png`;
    await backend.saveTexture(project, id, `${channel}.png`, data);
  }
  const next = { ...text, textures };
  await backend.saveMaterial(project, id, JSON.stringify(next, null, 1));
  return next;
}

/** Aus Dateien von Substance Painter wird je Material eins. Liefert die Kennungen. */
export async function addMaterials(project: string, files: File[]): Promise<string[]> {
  const { sets, unknown } = groupFiles(files);
  if (unknown.length) throw new Error(`Nicht erkannt: ${unknown.join(', ')}. Gebraucht werden PNG-Dateien, deren Name auf ${CHANNELS.map(({ label }) => `_${label}`).join(', ')} endet.`);
  // Erst alles prüfen, damit kein halbes Material zurückbleibt
  await Promise.all([...sets.values()].flatMap((set) => Object.values(set)).map(readPng));
  const ids: string[] = [];
  for (const [name, set] of sets) {
    const id = MATERIAL_ID + (await backend.createMaterial(project, name, JSON.stringify(newMaterial(name), null, 1)));
    await putTextures(project, id, newMaterial(materialName(id)), set);
    ids.push(id);
  }
  return ids;
}

/** Dasselbe Material noch einmal, mit denselben Bildern. Unreal erkennt gleiche Bilder und legt sie nur einmal an (paint.py). Liefert die Kennung. */
async function duplicateMaterial(project: string, id: string, text: MaterialText): Promise<string> {
  const name = cleanName(`${text.name} Kopie`);
  const made = MATERIAL_ID + (await backend.createMaterial(project, name, JSON.stringify({ ...text, name: `${text.name} Kopie`, textures: {} }, null, 1)));
  try {
    for (const file of Object.values(text.textures)) {
      const url = await backend.texture(project, id, file);
      const data = await (await fetch(url)).arrayBuffer().finally(() => URL.revokeObjectURL(url));
      await backend.saveTexture(project, made, file, new Uint8Array(data));
    }
    await backend.saveMaterial(project, made, JSON.stringify({ ...text, name: `${text.name} Kopie` }, null, 1));
  } catch (e) {
    await backend.remove(project, made);
    throw e;
  }
  return made;
}

/** Dateien, die auf ein offenes Material fallen, ersetzen seine Bilder. */
export async function replaceTextures(project: string, entry: Entry, files: File[]): Promise<void> {
  const { sets, unknown } = groupFiles(files);
  if (unknown.length || sets.size > 1) throw new Error(unknown.length ? `Nicht erkannt: ${unknown.join(', ')}.` : 'Das sind Bilder für mehrere Materialien. Zieh sie in die Bibliothek, dann entsteht je Material eins.');
  await putTextures(project, entry.id, parseMaterial(entry.text), [...sets.values()][0]!);
}

function FileButton({ label, many = false, className = 'small', disabled, onFiles }: { label: string; many?: boolean; className?: string; disabled?: boolean; onFiles: (files: File[]) => void }) {
  const input = useRef<HTMLInputElement>(null) as RefObject<HTMLInputElement>;
  return (
    <>
      <button type="button" className={className} disabled={disabled} onClick={() => input.current.click()}>{label}</button>
      <input ref={input} type="file" accept=".png,image/png" multiple={many} hidden aria-label={label} onChange={(e) => { const files = [...(e.target.files ?? [])]; e.target.value = ''; if (files.length) onFiles(files); }} />
    </>
  );
}

/** Steht über den Kacheln der Materialien. */
export function MaterialDrop({ onFiles }: { onFiles: (files: File[]) => void }) {
  return (
    <div className="drop">
      <p><strong>Bilder aus Substance Painter hierher ziehen</strong><br /><span className="muted">BaseColor, Normal und OcclusionRoughnessMetallic als PNG, auch für mehrere Materialien auf einmal</span></p>
      <FileButton className="primary" label="Dateien wählen" many onFiles={onFiles} />
    </div>
  );
}

const used = (count: number) => (count === 1 ? 'Ein Gebäude trägt es' : count ? `${count} Gebäude tragen es` : 'Noch nirgends benutzt');
export const describeMaterial = (entry: Entry, all: Entry[]): string => used(all.filter((one) => usesOf(one).some((use) => use.material === materialName(entry.id))).length);

/** Ein Material groß, mit Bildern und Farbe. */
export function MaterialView({ project, entry, entries, attempt, say, refresh, onOpen }: { project: string; entry: Entry; entries: Entry[]; attempt: Attempt; say: (text: string) => void; refresh: () => Promise<void>; onOpen: (id: string | null) => void }) {
  const name = materialName(entry.id);
  const [text, setText] = useState(() => parseMaterial(entry.text));
  const [shape, setShape] = useState<'Ball' | 'Wall'>('Ball');
  const [loaded, setLoaded] = useState<Loaded | null>(null);
  const [version, setVersion] = useState(0);
  const [asked, setAsked] = useState(false);
  const pending = useRef<{ timer: ReturnType<typeof setTimeout>; text: MaterialText } | null>(null);
  const parts = useMemo(() => singlePart(shape), [shape]);
  const wearing = entries.filter((one) => usesOf(one).some((use) => use.material === name));

  useEffect(() => {
    let gone = false;
    void loadEntry(project, entry).then((found) => { if (!gone) setLoaded(found); });
    return () => { gone = true; };
  }, [project, entry.id, entry.stamp]); // eslint-disable-line react-hooks/exhaustive-deps
  useEffect(() => onTextures(entry.id, () => setVersion((v) => v + 1)), [entry.id]);
  useEffect(() => { if (!pending.current) setText(parseMaterial(entry.text)); }, [entry.text]);

  const flush = async () => {
    const wait = pending.current;
    if (!wait) return;
    clearTimeout(wait.timer);
    await attempt(() => backend.saveMaterial(project, entry.id, JSON.stringify(wait.text, null, 1)));
    // Inzwischen kann schon die nächste Änderung warten
    if (pending.current === wait) pending.current = null;
    await refresh();
  };
  const latest = useRef(flush);
  latest.current = flush;
  useEffect(() => () => void latest.current(), []);
  const change = (values: Partial<MaterialText>) => {
    const next = { ...text, ...values };
    setText(next);
    recolor(name, next);
    if (pending.current) clearTimeout(pending.current.timer);
    pending.current = { text: next, timer: setTimeout(() => void latest.current(), 300) };
  };
  const put = (channel: Channel, file: File) => attempt(async () => {
    await flush();
    setText(await putTextures(project, entry.id, text, { [channel]: file }));
    await refresh();
  });
  const send = () => attempt(async () => {
    await flush();
    await backend.toUnreal(project, entry.id);
    await refresh();
    say('Übergeben. Alle Gebäude in Unreal, die dieses Material tragen, sehen nach ein paar Sekunden so aus.');
  });

  return (
    <div className="kit">
      <div className="stage">
        <Viewer kit={loaded} parts={parts} selected={null} frame={shape} floor version={version} onPick={() => undefined} />
        <div className="over modes" role="group" aria-label="Ansicht">
          <button aria-pressed={shape === 'Ball'} onClick={() => setShape('Ball')}>Kugel</button>
          <button aria-pressed={shape === 'Wall'} onClick={() => setShape('Wall')}>Wand, 6 × 3 m</button>
        </div>
      </div>
      <aside className="panel">
        <section className="actions">
          <h2>{nameOf(entry)} <StateChip entry={entry} /></h2>
          <button className="primary" disabled={entry.unreal === 'same'} onClick={() => void send()}>{entry.unreal === 'same' ? 'In Unreal ist dieser Stand' : 'An Unreal übergeben'}</button>
          <p className="muted">Mit einem Gebäude kommen seine Materialien von allein mit.</p>
        </section>
        <section>
          <h3>Farbe</h3>
          <label className="field"><span>Einfärben</span>
            <span className="row"><input type="color" value={text.tint} onChange={(e) => change({ tint: e.target.value })} /><code>{text.tint}</code></span>
          </label>
          <label className="field"><span>Helligkeit</span>
            <span className="row"><input type="range" min={20} max={400} step={5} value={Math.round(text.brightness * 100)} onChange={(e) => change({ brightness: Number(e.target.value) / 100 })} /><output>{Math.round(text.brightness * 100)}<small> %</small></output></span>
          </label>
          <button className="small" disabled={text.tint === '#ffffff' && text.brightness === 1} onClick={() => change({ tint: '#ffffff', brightness: 1 })}>Originalfarbe</button>
          <p className="muted">Die Farbe liegt über der BaseColor. Ist das Bild dunkel, hilft mehr Helligkeit.</p>
        </section>
        <section>
          <h3>Texturen</h3>
          {CHANNELS.map(({ id, label }) => (
            <div key={id} className="texture">
              <Picture project={project} entry={entry} file={text.textures[id]} />
              <span>{label}</span>
              <FileButton label={text.textures[id] ? 'Ersetzen' : 'Wählen'} onFiles={([file]) => void put(id, file!)} />
            </div>
          ))}
        </section>
        <section>
          <h3>Größe</h3>
          <label className="field"><span>Ein Bild deckt</span>
            <span className="row"><input type="range" min={0.25} max={12} step={0.25} value={text.size} onChange={(e) => { change({ size: Number(e.target.value) }); setShape('Wall'); }} /><output>{text.size.toLocaleString('de-DE')}<small> m</small></output></span>
          </label>
          <p className="muted">Wirkt auf Wänden, Dächern, Rahmen und allem, was das Spiel in Metern misst. Auf Fensterglas, Türen und Papierfenstern füllt ein Bild immer die ganze Fläche, und Teile mit eigenem Material aus Blender behalten ihre UVs.</p>
        </section>
        <section>
          <h3>Allgemein</h3>
          <label className="field"><span>Name</span><input value={text.name} onChange={(e) => change({ name: e.target.value })} /></label>
          <button className="small" onClick={() => void attempt(async () => { await flush(); const made = await duplicateMaterial(project, entry.id, text); await refresh(); onOpen(made); say('Kopie angelegt. Farbe, Helligkeit und Größe gehören nur ihr, die Bilder liegen in Unreal trotzdem nur einmal.'); })}>Material duplizieren</button>
          <p className="muted">Für andere Farben oder Größen mit denselben Bildern.</p>
          <p className="muted">{wearing.length ? 'Benutzt in: ' : used(0)}{wearing.map((one) => <button key={one.id} className="link" onClick={() => onOpen(one.id)}>{nameOf(one)}</button>)}</p>
          {asked ? (
            <div className="ask"><p>{nameOf(entry)} in den Papierkorb der Bibliothek legen?</p>
              <div className="row"><button className="small danger" onClick={() => void attempt(async () => { await flush(); await backend.remove(project, entry.id); await refresh(); onOpen(null); })}>Löschen</button><button className="small" onClick={() => setAsked(false)}>Behalten</button></div>
            </div>
          ) : <button className="small danger" disabled={wearing.length > 0} title={wearing.length ? 'Erst von den Gebäuden nehmen' : undefined} onClick={() => setAsked(true)}>Löschen</button>}
        </section>
      </aside>
    </div>
  );
}

function Picture({ project, entry, file }: { project: string; entry: Entry; file: string | undefined }) {
  const [url, setUrl] = useState<string | null>(null);
  useEffect(() => {
    let [gone, mine] = [false, ''];
    if (file) void backend.texture(project, entry.id, file).then((found) => { mine = found; if (gone) URL.revokeObjectURL(found); else setUrl(found); }, () => setUrl(null));
    return () => { gone = true; if (mine) URL.revokeObjectURL(mine); };
  }, [project, entry.id, entry.stamp, file]);
  return url && file ? <img src={url} alt="" /> : <span className="blank" />;
}

/** Abschnitt in den Einstellungen eines Gebäudes: je Oberfläche ein Material, für alle Module oder nur für das gewählte. */
export function PaintPanel({ loaded, module, uses, materials, disabled, single = false, onChange, onFiles, onOpen }: { loaded: Loaded | null; module: string | null; uses: PaintUse[]; materials: Entry[]; disabled: boolean; /** Ein Haus aus einem Stück. */ single?: boolean; onChange: (uses: PaintUse[]) => void; onFiles: (files: File[]) => void; onOpen: (id: string) => void }) {
  const at = module ?? '';
  const slots = useMemo(() => [...new Set(module ? loaded?.slots.get(module) : [...(loaded?.slots.values() ?? [])].flat())], [loaded, module]);
  const title = (name: string) => { const found = materials.find((one) => one.id === MATERIAL_ID + name); return found ? nameOf(found) : `${name} (fehlt)`; };
  return (
    <fieldset disabled={disabled}>
      <legend>Materialien <span className="muted">{module ? `nur ${moduleLabel(module)}` : 'ganzes Gebäude'}</span></legend>
      {disabled && <p className="muted">Eingebaute Teile lassen sich erst als eigener Bausatz ändern.</p>}
      {slots.map((slot) => {
        const own = uses.find((use) => use.module === at && use.slot === slot);
        const worn = chosen(uses, at, slot);
        const others = !module && uses.some((use) => use.module && use.slot === slot);
        const general = chosen(uses, '', slot);
        const original = slot.startsWith(SURFACE_SLOT) ? 'Standard (eingebaut)' : 'Wie in Blender';
        const { label, surface } = describeSlot(slot);
        const called = surface ? `${label}, ${surface}` : label;
        return (
          <div key={slot} className="field"><span>{label}{surface && <small className="muted surface">{surface}</small>}</span>
            <span className="row">
              <select aria-label={`Material für ${called}`} value={own ? `=${own.material}` : ''} onChange={(e) => onChange(choose(uses, at, slot, e.target.value ? e.target.value.slice(1) : null))}>
                <option value="">{module ? `Wie das Gebäude (${general ? title(general) : original})` : original}</option>
                {module && <option value="=">{original}</option>}
                {own?.material && !materials.some((one) => one.id === MATERIAL_ID + own.material) && <option value={`=${own.material}`}>{title(own.material)}</option>}
                {materials.map((one) => <option key={one.id} value={`=${materialName(one.id)}`}>{nameOf(one)}</option>)}
              </select>
              {worn && <button type="button" className="icon" aria-label={`${title(worn)} öffnen`} title="Material öffnen" onClick={() => onOpen(MATERIAL_ID + worn)}>›</button>}
            </span>
            {worn && !inMetres(slot) && <small className="muted wide-note">{slot.startsWith(SURFACE_SLOT) ? 'Ein Bild füllt hier die ganze Fläche.' : 'Behält seine UVs aus Blender.'} „Ein Bild deckt“ wirkt hier nicht.</small>}
            {others && <small className="muted wide-note">Einzelne Module tragen etwas anderes.</small>}
          </div>
        );
      })}
      {slots.some((slot) => slot.startsWith(SURFACE_SLOT)) && <p className="muted">„Standard (eingebaut)“ ist das Aussehen, das das Spiel selbst mitbringt. Seine Farbe wechselt von Haus zu Haus.</p>}
      <FileButton label="Neues Material aus Texturen" many onFiles={onFiles} />
      <p className="muted">{module ? 'Klick neben das Haus, um das ganze Gebäude einzustellen.' : single ? '' : 'Klick ein Modul an, um nur dieses einzustellen.'}</p>
    </fieldset>
  );
}
