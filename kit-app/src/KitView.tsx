import { useEffect, useMemo, useRef, useState, type ReactNode } from 'react';
import { BLENDER_KEY, nameOf, remember } from './App.js';
import { backend, isDesktop, type Entry, type NewModule } from './backend.js';
import { cleanName, freeName, parseKit, type KitFiles, type KitText, type OwnHouseText, type Variant } from './kitFile.js';
import { entryParts, houseParts, loadEntry, onTextures, sampleHouse, singlePart, streetParts } from './kits.js';
import { depths, findMissing, type House, type Range } from './layout.js';
import { StateChip } from './Library.js';
import { EXTRA, hasHarbour, hasTower, isWet } from './structure.js';
import { PaintPanel } from './Materials.js';
import { addOwnOverhangs, changeModules, Floors, RemoveModule } from './Modules.js';
import { moduleLabel, RULES, SLOT, slotOf } from './rules.js';
import type { Loaded } from './scene.js';
import { Thumb } from './Thumb.js';
import { Viewer } from './Viewer.js';

type Mode = 'house' | 'street' | 'module';
const ORDER = new Map(RULES.slots.map((slot, index) => [slot.id, index]));
const number = (value: number) => value.toLocaleString('de-DE');
/** So lange nach der letzten Änderung wird gespeichert. */
const SAVE_AFTER = 400;

interface Props {
  project: string;
  entry: Entry;
  taken: string[];
  attempt: <T>(work: () => Promise<T>) => Promise<T | undefined>;
  say: (text: string, bad?: boolean) => void;
  refresh: () => Promise<void>;
  onOpen: (id: string | null) => void;
  materials: Entry[];
  onFiles: (files: File[]) => void;
}

/** Module und Materialien des Bausatzes, dazu eine Zahl, die mit jeder nachgeladenen Textur steigt. */
function useKit(project: string, entry: Entry): [Loaded | null, number, string | null] {
  const [kit, setKit] = useState<Loaded | null>(null);
  const [problem, setProblem] = useState<string | null>(null);
  const [version, setVersion] = useState(0);
  useEffect(() => {
    let gone = false;
    loadEntry(project, entry).then((found) => { if (!gone) { setKit(found); setProblem(null); } }, (e: Error) => { if (!gone) setProblem(e.message); });
    return () => { gone = true; };
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [project, entry.id, entry.stamp]);
  useEffect(() => onTextures(entry.id, () => setVersion((v) => v + 1)), [entry.id]);
  return [kit, version, problem];
}

export function KitView(props: Props) {
  return props.entry.kind === 'house' || props.entry.kind === 'known' ? <OwnHouse {...props} /> : <Kit {...props} />;
}

/** Ein echtes Haus: seine Form aus den amtlichen Daten oder das eigene Modell, das es ersetzt. Einzustellen gibt es nichts. */
function OwnHouse({ project, entry, attempt, say, refresh, onOpen, materials, onFiles }: Props) {
  const known = entry.kind === 'known';
  const [busy, setBusy] = useState(false);
  const inBlender = () => attempt(async () => {
    setBusy(true);
    try {
      say(await backend.openHouse(project, entry.id, remember(BLENDER_KEY)));
    } finally {
      setBusy(false);
    }
  });
  const [loaded, version, problem] = useKit(project, entry);
  const parts = useMemo(() => entryParts(entry), [entry.text]); // eslint-disable-line react-hooks/exhaustive-deps
  const text = JSON.parse(entry.text) as OwnHouseText;
  const triangles = loaded ? [...loaded.modules.values()].reduce((sum, module) => sum + module.triangles, 0) : 0;
  return (
    <div className="kit">
      <div className="stage"><Viewer kit={loaded} parts={parts} selected={null} frame="house" floor version={version} onPick={() => undefined} />{problem && <p className="over problem">{problem}</p>}</div>
      <aside className="panel">
        {known && (
          <section className="actions"><h2>{nameOf(entry)} <StateChip entry={entry} /></h2>
            <button className="primary" disabled={busy || !isDesktop} onClick={() => void inBlender()} title={isDesktop ? undefined : 'Nur in der Desktop-App'}>In Blender bearbeiten</button>
            <p className="muted">Echtes Haus <code>{text.building}</code>, {number(triangles)} Dreiecke. Im Spiel stehen an dieser Form Fenster und Türen aus dem Bausatz der Region.</p>
            <p className="muted">Blender öffnet die Form als Rohbau. „Haus ans Spiel übergeben“ setzt dein Modell an seine Stelle.</p>
            <p className="muted source">{text.source}</p>
          </section>
        )}
        {!known && (
          <>
          <section><h2>{nameOf(entry)} <StateChip entry={entry} /></h2>
            <p className="muted">Eigenes Modell für das echte Haus <code>{text.building}</code>, {number(triangles)} Dreiecke. Seine Form änderst du in der Blender-Datei, aus der es kommt.</p>
            {entry.unreal !== 'same' && <button className="primary" onClick={() => void attempt(async () => { await backend.toUnreal(project, entry.id); await refresh(); })}>Materialien an Unreal übergeben</button>}
          </section>
          <PaintPanel single loaded={loaded} module={null} uses={text.paint ?? []} materials={materials} disabled={false} onFiles={onFiles} onOpen={onOpen} onChange={(paint) => void attempt(async () => {
            await backend.saveKit(project, entry.id, JSON.stringify({ paint }));
            await refresh();
            say('Gespeichert. Der offene Unreal-Editor übernimmt es nach ein paar Sekunden.');
          })} />
          </>
        )}
      </aside>
    </div>
  );
}

function Kit({ project, entry, taken, attempt, say, refresh, onOpen, materials, onFiles }: Props) {
  const builtin = entry.kind === 'builtin';
  const [kit, setKit] = useState<KitText>(() => parseKit(entry.text));
  const [house, setHouse] = useState<House>(() => sampleHouse(parseKit(entry.text)));
  const [kind, setKind] = useState(() => parseKit(entry.text).kinds[0] ?? 'Home');
  const [mode, setMode] = useState<Mode>('house');
  const [region, setRegion] = useState(() => parseKit(entry.text).regions[0] ?? 'North');
  const [count, setCount] = useState(8);
  const [module, setModule] = useState<string | null>(null);
  const [shelf, setShelf] = useState<'modules' | 'variants'>('modules');
  const [adding, setAdding] = useState(false);
  // Ein neues Material soll zu sehen sein, nicht die blaue Markierung darüber
  const [bare, setBare] = useState(false);
  useEffect(() => setBare(false), [module]);
  const [busy, setBusy] = useState(false);
  const [loaded, version, problem] = useKit(project, entry);

  // Speichern: kurz nach der letzten Änderung. Bis dahin gilt, was hier steht, nicht was auf der Platte liegt
  const pending = useRef<{ timer: ReturnType<typeof setTimeout>; text: string } | null>(null);
  const saving = useRef<Promise<unknown>>(Promise.resolve());
  const flush = async () => {
    const wait = pending.current;
    if (wait) {
      clearTimeout(wait.timer);
      pending.current = null;
      saving.current = saving.current.then(() => attempt(() => backend.saveKit(project, entry.id, wait.text)));
    }
    await saving.current;
  };
  const latest = useRef(flush);
  latest.current = flush;
  useEffect(() => () => void latest.current(), []);
  useEffect(() => {
    if (!pending.current) setKit(parseKit(entry.text));
  }, [entry.text]);

  const missing = findMissing(kit);
  const change = (values: Partial<KitText>) => {
    const next = { ...kit, ...values };
    setKit(next);
    setHouse((known) => ({ ...known, width: next.width, height: next.height, flat: next.flat }));
    if (pending.current) clearTimeout(pending.current.timer);
    pending.current = { text: JSON.stringify(next, null, 1), timer: setTimeout(() => void latest.current(), SAVE_AFTER) };
  };

  const quay = kit.type === 'quay';
  const structure = kit.type === 'structure';
  /** Nur Häuser haben Tiefe, Straße und Gebäudeart. */
  const plain = !quay && !structure;
  const known = depths(kit);
  const built = useMemo(() => (!plain ? (missing.length ? null : house) : known.length ? { ...house, deep: known.includes(house.deep) ? house.deep : known.reduce((best, deep) => (Math.abs(deep - house.deep) < Math.abs(best - house.deep) ? deep : best)) } : null), [house, known.join(), plain, missing.length]); // eslint-disable-line react-hooks/exhaustive-deps
  const shape = JSON.stringify([kit.type, kit.modules, kit.width, kit.height, kit.flat, kit.regions, kit.kinds, kit.share, kit.wide, kit.deep, kit.floors, kit.verge, kit.step, kit.step_houses]);
  const view = useMemo(() => {
    if (mode === 'module' && module) return { parts: singlePart(module), houses: 0 };
    if (mode === 'street') return streetParts(kit, region, kind, count, house.seed);
    return { parts: built ? houseParts(kit, { ...built, shop: kind === 'Shop' }) : [], houses: 1 };
  }, [mode, mode === 'module' ? module : null, built, kind, region, count, shape]); // eslint-disable-line react-hooks/exhaustive-deps
  const what = quay ? 'Mauer' : structure ? 'Bauwerke' : 'Haus';
  const triangles = loaded ? view.parts.reduce((sum, part) => sum + (loaded.modules.get(part.module)?.triangles ?? 0), 0) : 0;
  const modules = useMemo(() => [...kit.modules].sort((a, b) => (ORDER.get(slotOf(a)) ?? 99) - (ORDER.get(slotOf(b)) ?? 99) || (a < b ? -1 : 1)), [kit.modules]);

  /** Eingebaute Teile bleiben, wie sie sind: Die erste Änderung geschieht an einer eigenen Kopie. */
  const copy = () => attempt(async () => {
    const name = await backend.copy(project, entry.id, freeName(builtin ? kit.name : `${kit.name}_2`, taken));
    await refresh();
    say(builtin ? `${name} ist jetzt dein eigener Bausatz. Hier lässt sich alles ändern.` : `${name} ist angelegt.`);
    onOpen(name);
    return name;
  });
  const inBlender = (add: NewModule | null = null) => attempt(async () => {
    setBusy(true);
    try {
      await flush();
      const wish = { wide: house.wide, deep: built?.deep ?? house.deep, floors: house.floors, kind, seed: house.seed };
      const id = builtin ? await copy() : entry.id;
      setAdding(false);
      if (id) say(await backend.openBlender(project, id, module && !add ? [module] : [], add, wish, remember(BLENDER_KEY)));
    } finally {
      setBusy(false);
    }
  });
  const toUnreal = () => attempt(async () => {
    setBusy(true);
    try {
      await flush();
      await backend.toUnreal(project, entry.id);
      await refresh();
      say('Übergeben. Der offene Unreal-Editor liest den Bausatz nach ein paar Sekunden ein, nach Play erst, wenn es beendet ist.');
    } finally {
      setBusy(false);
    }
  });
  const changeKit = (work: (files: KitFiles) => KitFiles | Promise<KitFiles>, done: string | (() => string)) => void attempt(async () => {
    setBusy(true);
    try {
      await flush();
      await changeModules(project, entry.id, work);
      setModule(null);
      setMode((now) => (now === 'module' ? 'house' : now));
      await refresh();
      say(typeof done === 'string' ? done : done());
    } finally {
      setBusy(false);
    }
  });
  const addOverhang = () => {
    let done = '';
    changeKit(async (files) => {
      const next = await addOwnOverhangs(files);
      done = next.done;
      return { text: next.text, modules: next.modules };
    }, () => done);
  };
  const paint = (uses: KitText['paint']) => { setBare(true); change({ paint: uses }); void flush().then(refresh); };
  const saveVariants = (variants: Variant[]) => attempt(async () => {
    await backend.saveVariants(project, entry.id, variants);
    await refresh();
  });
  const showVariant = (variant: Variant) => {
    setKind(variant.kind);
    setHouse((now) => ({ ...now, wide: variant.wide, deep: variant.deep, floors: variant.floors, seed: variant.seed }));
    setMode('house');
    setModule(null);
  };
  const variantHouse = (variant: Variant): House => ({ width: kit.width, height: kit.height, flat: kit.flat, wide: variant.wide, deep: variant.deep, floors: variant.floors, shop: variant.kind === 'Shop', seed: variant.seed });
  /** In der Reihenfolge der Regeln, wie Blender sie schreibt: Sonst sähe dieselbe Auswahl dort geändert aus. */
  const toggle = (rules: { id: string }[], list: string[], id: string) => rules.map((rule) => rule.id).filter((one) => list.includes(one) !== (one === id));

  return (
    <div className="kit">
      <div className="stage">
        <Viewer kit={loaded} parts={view.parts} selected={mode === 'module' || bare ? null : module} frame={`${mode}|${mode === 'module' ? module : ''}|${mode === 'street' ? count : mode === 'house' ? [house.wide, built?.deep, house.floors, kit.width, kit.height] : ''}`} floor={mode !== 'module'} water={quay || (structure && isWet(kit))} version={version} onPick={(found) => { if (mode !== 'module') { setModule(found); if (found) setShelf('modules'); } }} />
        <div className="over modes" role="group" aria-label="Ansicht">
          <button aria-pressed={mode === 'house'} onClick={() => setMode('house')}>{quay ? 'Am Ufer' : structure ? 'Im Spiel' : 'Ein Haus'}</button>
          {plain && <button aria-pressed={mode === 'street'} onClick={() => setMode('street')}>Straße</button>}
          <button aria-pressed={mode === 'module'} disabled={!module} title={module ? undefined : 'Erst ein Modul anklicken'} onClick={() => setMode('module')}>Modul</button>
        </div>
        {problem && <p className="over notice problem">{problem}</p>}
        {!problem && mode === 'house' && !built && <p className="over notice problem">Es fehlt: {missing.join(', ')}</p>}
        {mode === 'street' && !view.houses && <p className="over notice">Für diese Region und Gebäudeart gilt der Bausatz nicht.</p>}
        <p className="over facts">{number(view.parts.length)} Teile · {number(triangles)} Dreiecke</p>
        <div className="shelf-strip">
          <div className="tabs" role="tablist">
            <button role="tab" aria-selected={shelf === 'modules'} onClick={() => setShelf('modules')}>Module <span className="muted">{modules.length}</span></button>
            <button role="tab" aria-selected={shelf === 'variants'} onClick={() => setShelf('variants')}>Varianten <span className="muted">{entry.variants.length}</span></button>
          </div>
          <div className="strip">
            {shelf === 'modules' && (
              <button className={adding ? 'tile small add active' : 'tile small add'} aria-pressed={adding} onClick={() => setAdding(!adding)}><span className="plus" aria-hidden="true">+</span><span className="tile-name">Neues Modul</span></button>
            )}
            {shelf === 'modules' && modules.map((name) => (
              <button key={name} className={module === name ? 'tile small active' : 'tile small'} aria-pressed={module === name} onClick={() => setModule(module === name ? null : name)} onDoubleClick={() => { setModule(name); setMode('module'); }}>
                <Thumb project={project} entry={entry} parts={() => singlePart(name)} id={name} />
                <span className="tile-name">{moduleLabel(name)}</span>
              </button>
            ))}
            {shelf === 'variants' && !entry.variants.length && <p className="empty">Stelle rechts {quay ? 'eine Mauer' : structure ? 'die Bauwerke' : 'ein Haus'} ein und drücke „Als Variante merken“.</p>}
            {shelf === 'variants' && <p className="empty">Eine Variante merkt sich nur {plain ? 'Größe, Gebäudeart und Zufall' : 'Größe und Zufall'}. Materialien gelten für alle. Für andere Materialien leg unten rechts eine Kopie des Bausatzes an.</p>}
            {shelf === 'variants' && entry.variants.map((variant) => (
              <div key={variant.id} className="tile small">
                <button className="cover" aria-label={`${variant.name} zeigen`} onClick={() => showVariant(variant)} />
                <Thumb project={project} entry={entry} parts={() => houseParts(kit, variantHouse(variant))} id={`${shape}|${JSON.stringify(variant)}`} />
                <input className="tile-name" defaultValue={variant.name} aria-label="Name der Variante" onBlur={(e) => { const name = e.target.value.trim(); if (name && name !== variant.name) void saveVariants(entry.variants.map((one) => (one.id === variant.id ? { ...one, name } : one))); }} />
                <button className="icon remove" aria-label={`${variant.name} entfernen`} onClick={() => void saveVariants(entry.variants.filter((one) => one.id !== variant.id))}>×</button>
              </div>
            ))}
          </div>
        </div>
      </div>

      <aside className="panel">
        <section className="actions">
          <h2>{nameOf(entry)} <StateChip entry={entry} /></h2>
          <button className="primary" disabled={busy || !isDesktop} onClick={() => void inBlender()} title={isDesktop ? undefined : 'Nur in der Desktop-App'}>
            {module ? `${moduleLabel(module)} in Blender bearbeiten` : 'In Blender bearbeiten'}
          </button>
          {!builtin && <button disabled={busy || entry.unreal === 'same' && !pending.current || missing.length > 0} onClick={() => void toUnreal()}>{entry.unreal === 'same' ? 'In Unreal ist dieser Stand' : 'An Unreal übergeben'}</button>}
          <div className="row">
            <button className="small" onClick={() => void copy()}>{builtin ? 'Eigenen Bausatz daraus machen' : 'Kopie anlegen'}</button>
            {!builtin && <Remove name={nameOf(entry)} inUnreal={entry.unreal !== 'missing'} onRemove={() => void attempt(async () => { await backend.remove(project, entry.id); await refresh(); onOpen(null); })} />}
          </div>
        </section>

        {adding && <AddModule kit={kit} chosen={module} busy={busy} builtin={builtin} onAdd={(add) => void inBlender(add)} />}

        {module && !adding && (
          <section>
            <h3>{moduleLabel(module)}</h3>
            <p className="muted">{SLOT.get(slotOf(module))?.text}</p>
            {loaded?.modules.get(module) && <p className="muted">{loaded.modules.get(module)!.size.map((value) => value.toLocaleString('de-DE', { maximumFractionDigits: 2 })).join(' × ')} m · {number(loaded.modules.get(module)!.triangles)} Dreiecke</p>}
            {!builtin && <RemoveModule kit={kit} module={module} busy={busy} onChange={changeKit} />}
          </section>
        )}

        <PaintPanel loaded={loaded} module={module} uses={kit.paint} materials={materials} disabled={builtin} onFiles={onFiles} onOpen={onOpen} onChange={paint} />

        {plain && !builtin && <Floors project={project} kit={kit} loaded={loaded} materials={materials} busy={busy} builtin={builtin} onChange={changeKit} onPaint={paint} onPick={setModule} onOpen={onOpen} />}

        <section>
          <h3>{mode === 'street' ? 'Straße' : what}</h3>
          {mode === 'street' ? (
            <>
              <Pick label="Region" value={region} list={RULES.regions} onChange={setRegion} />
              <Slider label="Häuser" value={count} low={1} high={30} onChange={setCount} />
            </>
          ) : (
            <>
              {(!structure || hasHarbour(kit)) && <Slider label={quay ? 'Lang' : structure ? 'Kai lang' : 'Breit'} unit={structure ? 'Stücke' : 'Module'} value={house.wide} low={1} high={Math.max(20, kit.wide[1])} onChange={(wide) => setHouse({ ...house, wide })} />}
              {plain && known.length > 1 && <Slider label="Tief" unit="Module" value={built?.deep ?? 0} low={known[0]!} high={known.at(-1)!} onChange={(deep) => setHouse({ ...house, deep })} />}
              {(plain || (structure && hasTower(kit))) && <Slider label={structure ? 'Abschnitte' : 'Stockwerke'} value={house.floors} low={1} high={Math.max(20, kit.floors[1])} onChange={(floors) => setHouse({ ...house, floors })} />}
            </>
          )}
          {plain && <Pick label="Gebäudeart" value={kind} list={RULES.kinds} onChange={setKind} />}
          <div className="field"><span>Zufall</span>
            <span className="row"><input type="number" min={0} max={100000} value={house.seed} aria-label="Zufallszahl" onChange={(e) => setHouse({ ...house, seed: Math.min(Math.max(Math.trunc(Number(e.target.value)) || 0, 0), 100000) })} />
              <button className="small" onClick={() => setHouse({ ...house, seed: (house.seed + 1) % 100001 })}>{quay ? 'Andere Mauer' : structure ? 'Andere Mischung' : 'Anderes Haus'}</button></span>
          </div>
          {mode !== 'street' && !builtin && (
            <button className="small" disabled={!built} onClick={() => {
              const id = `v${Date.now().toString(36)}`;
              void saveVariants([...entry.variants, { id, name: `Variante ${entry.variants.length + 1}`, wide: house.wide, deep: built!.deep, floors: house.floors, kind, seed: house.seed }]);
              setShelf('variants');
            }}>Als Variante merken</button>
          )}
        </section>

        {structure && (
          <section>
            <p className="muted">Ersetzt im Spiel die eingebauten Bauwerke. Was hier fehlt, bleibt eingebaut. „{SLOT.get(EXTRA)?.label}“ kommt im Hafen dazu.</p>
            {missing.length > 0 && <p className="problem">Es fehlt: {missing.join(', ')}</p>}
          </section>
        )}
        {!structure && <fieldset disabled={builtin}>
          <legend>Bausatz</legend>
          {builtin && <p className="muted">Eingebaute Teile lassen sich erst als eigener Bausatz ändern.</p>}
          <div className="pair">
            <Metres label="Modul breit" value={kit.width} onChange={(width) => change({ width })} />
            <Metres label={quay ? 'Kante über Wasser' : 'Stockwerk hoch'} value={kit.height} onChange={(height) => change({ height })} />
          </div>
          {!quay && (
            <>
              <label className="check"><input type="checkbox" checked={kit.flat} onChange={(e) => change({ flat: e.target.checked })} /> Flachdach</label>
              <Limits label="Module breit" value={kit.wide} onChange={(wide) => change({ wide })} />
              <Limits label="Module tief" value={kit.deep} onChange={(deep) => change({ deep })} />
              <Limits label="Stockwerke" value={kit.floors} onChange={(floors) => change({ floors })} />
              {!kit.flat && <Overhang kit={kit} loaded={loaded} busy={busy} onAdd={addOverhang} onChange={(verge) => change({ verge })} />}
              <Slider label="Versatz in der Reihe" unit="cm" value={kit.step} low={-300} high={300} step={10} onChange={(step) => { change({ step }); if (mode !== 'street') setMode('street'); }} />
              {kit.step !== 0 && <Slider label="Häuser je Treppe" value={kit.step_houses} low={2} high={12} onChange={(step_houses) => change({ step_houses })} />}
              <p className="muted">{kit.step ? `In einer geschlossenen Reihe steht jedes Haus ${number(Math.abs(kit.step) / 100)} m weiter ${kit.step > 0 ? 'vorn' : 'hinten'} als das links daneben, nach ${kit.step_houses} Häusern fängt es von vorn an.` : 'In einer geschlossenen Reihe stehen alle Häuser auf einer Linie.'}</p>
            </>
          )}
          {missing.length > 0 && <p className="problem">Es fehlt: {missing.join(', ')}</p>}
        </fieldset>}

        <fieldset disabled={builtin}>
          <legend>Wo es steht</legend>
          {structure && builtin && <p className="muted">Eingebaute Teile lassen sich erst als eigener Bausatz ändern.</p>}
          <Chips label="Regionen" empty="alle" list={RULES.regions} value={kit.regions} onToggle={(id) => change({ regions: toggle(RULES.regions, kit.regions, id) })} />
          {quay && <p className="muted">In jeder Bauzone „Kaimauer“ der Weltkarte.</p>}
          {plain && <Chips label="Gebäudearten" empty="alle Wohn- und Geschäftshäuser" list={RULES.kinds} value={kit.kinds} onToggle={(id) => change({ kinds: toggle(RULES.kinds, kit.kinds, id) })} />}
          <Towns label={quay ? 'Nur in diesen Zonen' : 'Nur in diesen Orten'} value={kit.towns} onChange={(towns) => change({ towns })} />
          <Slider label="Anteil" unit="%" value={Math.round(kit.share * 100)} low={0} high={100} onChange={(share) => change({ share: share / 100 })} />
        </fieldset>
      </aside>
    </div>
  );
}

/** Ein Modul, das es noch nicht gibt: wohin, wie es heißt und womit es in Blender anfängt. */
function AddModule({ kit, chosen, busy, builtin, onAdd }: { kit: KitText; chosen: string | null; busy: boolean; builtin: boolean; onAdd: (add: NewModule) => void }) {
  const slots = RULES.slots.filter((slot) => (slot.type ?? 'house') === kit.type).sort((a, b) => Number(b.extra ?? false) - Number(a.extra ?? false));
  const first = (id: string) => (chosen && slotOf(chosen) === id ? chosen : kit.modules.find((name) => slotOf(name) === id));
  /** Einen Kasten gibt es nur, wo die Größe feststeht. */
  const begin = (id: string) => (SLOT.get(id)?.extra ? '' : first(id) ?? (SLOT.get(id)?.low ? '' : chosen ?? kit.modules[0] ?? ''));
  const [slot, setSlot] = useState(() => (kit.type === 'structure' && hasHarbour(kit) ? slots[0]!.id : slotOf(chosen ?? kit.modules[0] ?? slots[0]!.id)));
  const [name, setName] = useState('');
  const [like, setLike] = useState(() => begin(slot));
  const entry = SLOT.get(slot)!;
  return (
    <section>
      <h3>Neues Modul</h3>
      <Pick label="Platz" value={slot} list={slots} onChange={(id) => { setSlot(id); setLike(begin(id)); }} />
      <p className="muted">{entry.text}</p>
      <label className="field"><span>Name</span><input value={name} maxLength={24} placeholder="z. B. Kantine" onChange={(e) => setName(e.target.value)} /></label>
      <Pick label="Anfangen mit" value={like} list={[...(entry.low ? [{ id: '', label: 'Einfacher Kasten' }] : []), ...kit.modules.map((id) => ({ id, label: moduleLabel(id) }))]} onChange={setLike} />
      <button className="primary" disabled={busy || !isDesktop} title={isDesktop ? undefined : 'Nur in der Desktop-App'} onClick={() => onAdd({ slot, name: name.trim(), like })}>In Blender bauen</button>
      <p className="muted">{builtin && 'Dabei entsteht dein eigener Bausatz. '}{entry.extra ? 'Beliebig viele Module sind möglich.' : 'Gibt es für den Platz schon ein Modul, wechseln sich beide ab.'}</p>
    </section>
  );
}

/** Fragt an Ort und Stelle nach, weil danach etwas fehlt. */
function Remove({ name, inUnreal, onRemove }: { name: string; inUnreal: boolean; onRemove: () => void }) {
  const [asked, setAsked] = useState(false);
  if (!asked) return <button className="small danger" onClick={() => setAsked(true)}>Löschen</button>;
  return (
    <div className="ask">
      <p>{name} in den Papierkorb der Bibliothek legen?{inUnreal && ` In Unreal bleibt er, bis du dort /Game/BuildingKits/${cleanName(name)} löschst.`}</p>
      <div className="row"><button className="small danger" onClick={onRemove}>Löschen</button><button className="small" onClick={() => setAsked(false)}>Behalten</button></div>
    </div>
  );
}

/** An beiden Giebeln, sobald eine Seite frei ist. Zwischen zwei Nachbarn schließt der gewöhnliche Giebel das Dach. */
function Overhang({ kit, loaded, busy, onAdd, onChange }: { kit: KitText; loaded: Loaded | null; busy: boolean; onAdd: () => void; onChange: (verge: number) => void }) {
  const ends = kit.modules.filter((name) => name.startsWith('RoofEndOpen'));
  if (!ends.length) {
    return (
      <div className="field wide"><button type="button" className="small" disabled={busy || !kit.modules.some((name) => /^RoofEnd\d/.test(name))} onClick={onAdd}>Giebel mit Überstand ergänzen</button>
        <p className="muted">Dann ragt das Dach über die Wand, sobald eine Hausseite frei ist. Häuser mit Nachbarn auf beiden Seiten bleiben, wie sie sind.</p>
      </div>
    );
  }
  const wide = Math.max(...ends.map((name) => loaded?.modules.get(name)?.geometry.boundingBox?.min.x ?? 0).map((value) => -value)) * kit.verge;
  return (
    <>
      <Slider label="Dachüberstand" unit="%" value={Math.round(kit.verge * 100)} low={30} high={250} step={10} onChange={(verge) => onChange(verge / 100)} />
      <p className="muted">{wide > 0 && `Ragt ${wide.toLocaleString('de-DE', { maximumFractionDigits: 2 })} m über die Wand. `}Beide Giebel eines Hauses sind gleich, am gleich hohen Nachbarhaus bleibt der Überstand schmal.</p>
    </>
  );
}

function Slider({ label, unit, value, low, high, step, onChange }: { label: string; unit?: string; value: number; low: number; high: number; step?: number; onChange: (value: number) => void }) {
  return (
    <label className="field"><span>{label}</span>
      <span className="row"><input type="range" min={low} max={high} step={step} value={value} onChange={(e) => onChange(Number(e.target.value))} /><output>{value}{unit && <small> {unit}</small>}</output></span>
    </label>
  );
}

function Pick({ label, value, list, onChange }: { label: string; value: string; list: { id: string; label: string }[]; onChange: (id: string) => void }) {
  return <label className="field"><span>{label}</span><select value={value} onChange={(e) => onChange(e.target.value)}>{list.map((one) => <option key={one.id} value={one.id}>{one.label}</option>)}</select></label>;
}

/** Zahlenfeld, das beim Tippen nichts verändert, bevor der Wert erlaubt ist. */
function Metres({ label, value, onChange }: { label: string; value: number; onChange: (centimetres: number) => void }) {
  const [text, setText] = useState(() => String(value / 100));
  useEffect(() => setText(String(Math.round(value * 100) / 10000)), [value]);
  const given = Number(text.replace(',', '.'));
  const ok = text.trim() !== '' && given >= 0.5 && given <= 20;
  return (
    <label className="field"><span>{label}</span>
      <span className="row"><input inputMode="decimal" className={ok ? '' : 'bad'} value={text} onChange={(e) => setText(e.target.value)} onBlur={() => (ok ? given * 100 !== value && onChange(given * 100) : setText(String(value / 100)))} onKeyDown={(e) => e.key === 'Enter' && e.currentTarget.blur()} /><output>m</output></span>
    </label>
  );
}

function Limits({ label, value, onChange }: { label: string; value: Range; onChange: (value: Range) => void }) {
  const limit = (text: string) => Math.min(Math.max(Math.trunc(Number(text)) || 1, 1), 40);
  return (
    <div className="field"><span>{label}</span>
      <span className="row">
        <input type="number" min={1} max={40} value={value[0]} aria-label={`${label} von`} onChange={(e) => { const low = limit(e.target.value); onChange([low, Math.max(low, value[1])]); }} />
        <span className="muted">bis</span>
        <input type="number" min={1} max={40} value={value[1]} aria-label={`${label} bis`} onChange={(e) => { const high = limit(e.target.value); onChange([Math.min(value[0], high), high]); }} />
      </span>
    </div>
  );
}

function Chips({ label, empty, list, value, onToggle }: { label: ReactNode; empty: string; list: { id: string; label: string }[]; value: string[]; onToggle: (id: string) => void }) {
  return (
    <div className="chips"><p>{label} <span className="muted">{value.length ? '' : `(keine gewählt: ${empty})`}</span></p>
      {list.map((one) => <button key={one.id} type="button" className="chip" aria-pressed={value.includes(one.id)} onClick={() => onToggle(one.id)}>{one.label}</button>)}
    </div>
  );
}

function Towns({ label, value, onChange }: { label: string; value: string[]; onChange: (towns: string[]) => void }) {
  const [text, setText] = useState(value.join(', '));
  useEffect(() => setText(value.join(', ')), [value.join()]); // eslint-disable-line react-hooks/exhaustive-deps
  const done = () => {
    const towns = text.split(',').map((town) => town.trim()).filter(Boolean);
    if (towns.join() !== value.join()) onChange(towns);
  };
  return <label className="field wide"><span>{label} <span className="muted">(leer: überall)</span></span><input value={text} placeholder="Hamburg, Bremen" onChange={(e) => setText(e.target.value)} onBlur={done} onKeyDown={(e) => e.key === 'Enter' && e.currentTarget.blur()} /></label>;
}
