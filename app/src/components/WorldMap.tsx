import { useCallback, useEffect, useMemo, useRef, useState } from 'react';
import { MapPack, parseZones, coverZones, isRandomZone, ARRANGED_USES, DEFAULT_BLEND_NM, MAX_ARRANGEMENT, HARBOUR_USES, SHORE_USES, harbourAccess, landProbe, kindOf, randomZones, rollArrangement, withArrangement, withKind, withUse, ZONE_KINDS, ZONE_USES, ZONE_WEATHERS, zoneId, type LonLat, type SeaArea, type WorldZone, type ZonePolygon, type ZoneSide, type ZoneUse, type ZoneWeather, type HarbourAccess } from '@bcs/core';
import { useStudio } from '../context';
import { download } from '../util';
import { areasAt, clampView, crossesItself, fitView, CONTENT_LABEL, isEditable, KIND_LABEL, keepZone, RANDOM_MODES, RANDOM_SIZES, regionInView, SIDE_LABEL, SIDES, unitBounds, USE_LABEL, WEATHER_LABEL, zoneSourceOf, zoneSummary, type MapView, type RandomMode, type RandomSize, type Size } from '../worldMap';
import { useFineMap } from '../projectMap';
import { useZones, zonesText } from '../worldZones';
import { SIDE_COLOR, WorldCanvas, zoneColor } from './WorldCanvas';
import mapUrl from '../../../world/world-base.bcsmap?url';
import areasUrl from '../../../world/sea-areas.json?url';

interface MapData {
  pack: MapPack;
  areas: SeaArea[];
}

/** Karte und Seegebiete bleiben geladen, wenn man die Ansicht wechselt. */
let loading: Promise<MapData> | null = null;
function loadMap(): Promise<MapData> {
  const get = async (url: string) => {
    const r = await fetch(url);
    if (!r.ok) throw new Error(`${url}: ${r.status}`);
    return r;
  };
  loading ??= Promise.all([get(mapUrl).then((r) => r.arrayBuffer()), get(areasUrl).then((r) => r.json() as Promise<SeaArea[]>)])
    .then(([map, areas]) => ({ pack: new MapPack(new Uint8Array(map)), areas }))
    .catch((e: unknown) => {
      loading = null;
      throw e;
    });
  return loading;
}

const SIDE_ZONE: Record<ZoneSide, string> = { friendly: 'Freundliche Zone', neutral: 'Neutrale Zone', enemy: 'Feindliche Zone' };
const MAX_RANDOM = 50;

/** Ansicht der Karte überlebt den Wechsel zu einer Klasse. */
let lastView: MapView | null = null;

/** Weltkarte: Seegebiete oder eigene Zonen einer Seite zuordnen. Das Spiel liest sie mit dem Baustein `ws_zones`. */
export function WorldMapView() {
  const { dispatch } = useStudio();
  const store = useZones();
  const { zones, change } = store;
  const fine = useFineMap();
  const [data, setData] = useState<MapData | null>(null);
  const [error, setError] = useState('');
  const [view, setView] = useState<MapView | null>(lastView);
  const size = useRef<Size>({ width: 0, height: 0 });
  const [selectedId, setSelectedId] = useState<string | null>(null);
  const [picked, setPicked] = useState<LonLat | null>(null);
  const [hovered, setHovered] = useState<ZonePolygon[] | null>(null);
  const [draft, setDraft] = useState<LonLat[] | null>(null);
  const [filter, setFilter] = useState('');
  const [counts, setCounts] = useState<Record<ZoneSide, number>>({ friendly: 4, neutral: 4, enemy: 4 });
  const [randomMode, setRandomMode] = useState<RandomMode>('free');
  const [scattering, setScattering] = useState(false);
  const [randomSize, setRandomSize] = useState<RandomSize>('medium');
  const zonesInput = useRef<HTMLInputElement>(null);
  const packInput = useRef<HTMLInputElement>(null);

  useEffect(() => {
    let stale = false;
    loadMap().then((d) => !stale && setData(d), (e: unknown) => !stale && setError((e as Error).message));
    return () => {
      stale = true;
    };
  }, []);

  const updateView = useCallback((v: MapView) => {
    lastView = v;
    setView(v);
  }, []);
  const onSize = useCallback((s: Size) => {
    size.current = s;
    if (s.width) updateView(clampView(lastView ?? { u: 0.53, v: 0.36, world: s.width * 1.6 }, s));
  }, [updateView]);

  const selected = zones.find((z) => z.id === selectedId) ?? null;
  const areas = data?.areas ?? [];
  const here = useMemo(() => (picked ? { zones: areasAt(zones, picked), areas: areasAt(areas, picked) } : null), [picked, zones, areas]);
  const map = fine.map ?? data?.pack;
  const [access, setAccess] = useState<HarbourAccess>('ok');
  const { map: fineMap, version: mapVersion } = fine;
  useEffect(() => {
    if (!map || !selected?.use || kindOf(selected) !== 'build' || !SHORE_USES.includes(selected.use)) return setAccess('ok');
    // Beim Ziehen eines Punkts nicht bei jeder Bewegung rechnen
    const timer = setTimeout(() => {
      const found = harbourAccess(selected, landProbe(map));
      const next = found === 'enclosed' && !HARBOUR_USES.includes(selected.use!) ? 'ok' : found;
      // Fehlen noch Kacheln, kommt mit ihnen der nächste Durchlauf
      if (!fineMap?.pending) setAccess(next);
    }, 150);
    return () => clearTimeout(timer);
  }, [map, fineMap, mapVersion, selected]);
  const highlight = hovered ?? (picked && !selected && here?.areas[0] ? here.areas[0].polygons : null);

  const show = (polygons: ZonePolygon[]) => size.current.width && updateView(fitView(unitBounds(polygons), size.current));

  const select = (zone: WorldZone | null) => {
    setSelectedId(zone?.id ?? null);
    setHovered(null);
  };

  const pick = (at: LonLat) => {
    const found = areasAt(zones, at);
    // Liegen mehrere Zonen übereinander, wählt jeder weitere Klick die nächste
    const now = found.findIndex((z) => z.id === selectedId);
    select(found[(now + 1) % Math.max(1, found.length)] ?? null);
    setPicked(at);
  };

  /** Ändert die gewählte Zone. Ab dann gehört sie dem, der sie geändert hat. */
  const edit = (patch: (z: WorldZone) => WorldZone, step = true) => selected && change(zones.map((z) => (z.id === selected.id ? patch(keepZone(z)) : z)), step);
  const setSide = (zone: WorldZone, side: ZoneSide) => change(zones.map((z) => (z.id === zone.id ? { ...keepZone(z), side } : z)));
  const remove = (zone: WorldZone) => {
    change(zones.filter((z) => z.id !== zone.id));
    if (zone.id === selectedId) select(null);
  };
  const add = (zone: Omit<WorldZone, 'id'>) => {
    const next = { id: zoneId(zone.name, zones.map((z) => z.id)), ...zone };
    change([...zones, next]);
    select(next);
  };
  const areaSide = (area: SeaArea): WorldZone | undefined => zones.find((z) => z.source === zoneSourceOf(area) && kindOf(z) === 'territory');
  const setAreaSide = (area: SeaArea, side: ZoneSide) => {
    const zone = areaSide(area);
    if (!zone) add({ name: area.nameDe, side, source: zoneSourceOf(area), polygons: area.polygons });
    else if (zone.side === side) remove(zone);
    else setSide(zone, side);
  };

  const finishDraft = () => {
    if (!draft || draft.length < 3) return;
    let n = 1;
    while (zones.some((z) => z.name === `Eigene Zone ${n}`)) n++;
    add({ name: `Eigene Zone ${n}`, side: 'enemy', polygons: [[draft]] });
    if (crossesItself(draft)) dispatch({ type: 'toast', kind: 'warn', text: 'Seiten der Zone kreuzen sich. Zieh die Punkte, bis sie sich nicht mehr schneiden.' });
    setDraft(null);
    setPicked(null);
  };

  const wanted = SIDES.reduce((n, s) => n + counts[s], 0);
  const randomCount = zones.filter(isRandomZone).length;
  /** Ersetzt die Zufallszonen des vorigen Laufs, alles andere bleibt. */
  const scatter = async () => {
    if (!data || !view) return;
    const kept = zones.filter((z) => !isRandomZone(z));
    const common = {
      counts,
      seed: Math.floor(Math.random() * 2 ** 32),
      isLand: (u: number, v: number) => data.pack.isLand(u, v),
      nameOf: (side: ZoneSide, n: number) => `${SIDE_ZONE[side]} ${n}`,
    };
    const cover = randomMode === 'cover';
    if (cover) {
      // Dauert ein bis zwei Sekunden: erst den Knopf zeichnen, dann rechnen
      setScattering(true);
      await new Promise((done) => setTimeout(done, 30));
      setScattering(false);
    }
    const added = cover ? coverZones(kept, common) : randomZones(kept, {
      ...common,
      region: regionInView(view, size.current),
      radius: [...RANDOM_SIZES[randomSize].radius],
    });
    if (!added.length) {
      dispatch({ type: 'toast', kind: 'warn', text: cover ? 'Alles Wasser gehört schon zu eigenen Zonen.' : 'Hier ist kein Platz auf See. Zeig einen Ausschnitt mit mehr Wasser oder nimm kleinere Zonen.' });
      return;
    }
    change([...kept, ...added]);
    select(null);
    setPicked(null);
    if (cover) updateView(clampView({ u: 0.5, v: 0.45, world: 0 }, size.current));
    dispatch(added.length < wanted && !cover
      ? { type: 'toast', kind: 'warn', text: `Nur ${added.length} von ${wanted} Zonen hatten Platz. Kleinere Zonen oder ein größerer Ausschnitt helfen.` }
      : { type: 'toast', kind: 'info', text: `${added.length} Zonen ${cover ? 'bedecken alles Wasser' : 'verteilt'}. Rückgängig nimmt sie wieder weg.` });
  };

  const keys = useRef<(e: KeyboardEvent) => void>(() => undefined);
  keys.current = (e) => {
    const typing = e.target instanceof HTMLInputElement;
    if (draft) {
      if (e.key === 'Escape') setDraft(null);
      else if (e.key === 'Enter') finishDraft();
      else if (e.key === 'Backspace' && !typing) setDraft(draft.slice(0, -1));
      return;
    }
    if (typing) return;
    if (e.key === 'z' && (e.ctrlKey || e.metaKey) && store.undo) {
      e.preventDefault();
      store.undo();
    } else if (e.key === 'Delete' && selected) remove(selected);
    else if (e.key === 'Escape') {
      select(null);
      setPicked(null);
    }
  };
  useEffect(() => {
    const listener = (e: KeyboardEvent) => keys.current(e);
    window.addEventListener('keydown', listener);
    return () => window.removeEventListener('keydown', listener);
  }, []);

  const fail = (e: unknown) => dispatch({ type: 'toast', kind: 'error', text: (e as Error).message });
  const query = filter.trim().toLowerCase();
  const matches = query ? areas.filter((a) => a.nameDe.toLowerCase().includes(query) || a.name.toLowerCase().includes(query)).slice(0, 12) : [];

  const sideButtons = (active: ZoneSide | undefined, onSide: (s: ZoneSide) => void, name: string) => (
    <span className="side-buttons" role="group" aria-label={`Seite von ${name}`}>
      {SIDES.map((s) => (
        <button key={s} className={active === s ? 'active' : ''} aria-pressed={active === s} style={active === s ? { borderColor: SIDE_COLOR[s], color: SIDE_COLOR[s] } : undefined} onClick={() => onSide(s)}>
          {SIDE_LABEL[s]}
        </button>
      ))}
    </span>
  );
  const areaRow = (a: SeaArea) => (
    <li key={a.id} onMouseEnter={() => setHovered(a.polygons)} onMouseLeave={() => setHovered(null)}>
      <button className="link area-name" onClick={() => { show(a.polygons); setHovered(null); }} title={`${a.name}. Klick zeigt das Gebiet`}>{a.nameDe}</button>
      {sideButtons(areaSide(a)?.side, (s) => setAreaSide(a, s), a.nameDe)}
    </li>
  );

  return (
    <div className="world">
      {error ? <div className="empty-state">Die Weltkarte lässt sich nicht laden: {error}</div> : !data ? <div className="empty-state">Weltkarte wird geladen …</div> : (
        <WorldCanvas
          map={fine.map ?? data.pack} base={data.pack} mapVersion={fine.version} areas={areas} zones={zones} selected={selected} picked={picked} highlight={highlight}
          view={view} onView={updateView} onSize={onSize}
          draft={draft} onDraft={setDraft} onDraftDone={finishDraft} onPick={pick}
          onEdit={(zone, step) => change(zones.map((z) => (z.id === zone.id ? zone : z)), step)}
        />
      )}
      <aside className="world-side" aria-label="Zonen">
        <div className="world-actions">
          {draft ? (
            <>
              <p className="world-help">Punkte auf die Karte klicken. Klick auf den ersten Punkt oder Enter schließt die Zone, Rücktaste nimmt den letzten Punkt weg.</p>
              <button className="primary" disabled={draft.length < 3} onClick={finishDraft}>Zone fertig</button>
              <button className="ghost" onClick={() => setDraft(null)}>Abbrechen</button>
            </>
          ) : (
            <>
              <button className="primary" disabled={!data} onClick={() => { setDraft([]); select(null); setPicked(null); }}>Eigene Zone zeichnen</button>
              <button className="ghost" disabled={!store.undo} onClick={() => store.undo?.()}>Rückgängig</button>
            </>
          )}
        </div>

        {store.conflict && (
          <div className="issue warning">
            Im Projekt liegen andere Zonen ({store.conflict.length}) als hier ({zones.length}).
            <div className="world-actions">
              <button className="small" onClick={() => { store.takeProject(); select(null); }}>Aus dem Projekt nehmen</button>
              <button className="small" onClick={() => void store.save(true)}>Mit diesen überschreiben</button>
            </div>
          </div>
        )}
        {store.available && store.mapMissing && (
          <div className="issue warning">
            Im Projekt fehlt das Kartenpaket, das Spiel hat dann keine Küsten. Im Unreal-Editor <strong>Tools › Weltkarte installieren</strong> öffnen und eine Karte wählen.
          </div>
        )}

        {selected && !draft && (
          <section className="world-zone">
            <div className="section-title">Gewählte Zone</div>
            <input value={selected.name} aria-label="Name der Zone" onChange={(e) => change(zones.map((z) => (z.id === selected.id ? { ...keepZone(z), name: e.target.value } : z)))} />
            <span className="side-buttons" role="group" aria-label={`Art von ${selected.name}`}>
              {ZONE_KINDS.map((k) => (
                <button key={k} className={kindOf(selected) === k ? 'active' : ''} aria-pressed={kindOf(selected) === k} onClick={() => kindOf(selected) !== k && edit((z) => withKind(z, k))}>{KIND_LABEL[k]}</button>
              ))}
            </span>
            {(kindOf(selected) === 'territory' || kindOf(selected) === 'spawn') && sideButtons(selected.side, (s) => setSide(selected, s), selected.name)}
            {kindOf(selected) === 'weather' && (
              <>
                <label className="zone-field"><span>Wetter</span>
                  <select value={selected.weather} onChange={(e) => edit((z) => ({ ...z, weather: e.target.value as ZoneWeather }))}>
                    {ZONE_WEATHERS.map((w) => <option key={w} value={w}>{WEATHER_LABEL[w]}</option>)}
                  </select>
                </label>
                <label className="zone-field"><span>Übergang am Rand (sm)</span>
                  <input type="number" min={0} step={1} value={selected.blend ?? DEFAULT_BLEND_NM} onChange={(e) => edit((z) => ({ ...z, blend: Math.max(0, Number(e.target.value) || 0) }))} />
                </label>
              </>
            )}
            {kindOf(selected) === 'spawn' && (
              <>
                <label className="zone-field"><span>Inhalt</span>
                  <select value={CONTENT_LABEL[selected.content!] ? selected.content : ''} onChange={(e) => edit((z) => ({ ...z, content: e.target.value || 'eigener' }))}>
                    {Object.entries(CONTENT_LABEL).map(([k, text]) => <option key={k} value={k}>{text}</option>)}
                    <option value="">Eigener Name</option>
                  </select>
                </label>
                {!CONTENT_LABEL[selected.content!] && (
                  <input key={selected.id} defaultValue={selected.content} aria-label="Eigener Inhalt" onBlur={(e) => { const content = e.target.value.trim(); if (content && content !== selected.content) edit((z) => ({ ...z, content })); else e.target.value = selected.content!; }} />
                )}
                <label className="zone-field"><span>Schwierigkeit</span>
                  <select value={selected.level ?? 1} onChange={(e) => edit((z) => ({ ...z, level: Number(e.target.value) }))}>
                    {[1, 2, 3, 4, 5].map((n) => <option key={n} value={n}>{n}{n === 1 ? ' (leicht)' : n === 5 ? ' (schwer)' : ''}</option>)}
                  </select>
                </label>
                <div className="muted world-id">Braucht einen Spawner im Level, dessen <code>ZoneContent</code> <code>{selected.content}</code> ist.</div>
              </>
            )}
            {kindOf(selected) === 'build' && (
              <label className="zone-field"><span>Was entsteht</span>
                <select value={selected.use} onChange={(e) => edit((z) => withUse(z, e.target.value as ZoneUse))}>
                  {ZONE_USES.map((u) => <option key={u} value={u}>{USE_LABEL[u]}</option>)}
                </select>
              </label>
            )}
            {kindOf(selected) === 'build' && ARRANGED_USES.includes(selected.use!) && (
              <>
                <label className="zone-field"><span>Anordnung</span>
                  <input key={`${selected.id} ${selected.arrangement ?? 0}`} type="number" min={0} max={MAX_ARRANGEMENT} defaultValue={selected.arrangement ?? 0} onBlur={(e) => { const number = Number(e.target.value); if (number !== (selected.arrangement ?? 0)) edit((z) => withArrangement(z, number)); else e.target.value = String(number); }} />
                </label>
                <div className="world-actions"><button className="ghost small" onClick={() => edit((z) => rollArrangement(z))}>Neu würfeln</button></div>
                <div className="muted world-id">Jede Nummer stellt Kräne, Hallen und Container anders auf. Mit derselben Nummer steht alles wieder genauso.</div>
              </>
            )}
            {access !== 'ok' && (
              <div className="issue warning">
                {access === 'noShore' ? 'Hier ist kein Ufer. Zieh die Zone so, dass Land und Wasser darin liegen.' : 'Von hier führt kein Wasser ins offene Meer, ein Schiff kommt nicht hin.'}
                {!fine.map && <> Bei kleinen Häfen hilft eine <strong>genauere Karte</strong>, siehe unten.</>}
              </div>
            )}
            <label className="zone-check"><input type="checkbox" checked={!selected.hidden} onChange={(e) => edit(({ hidden: _, ...z }) => (e.target.checked ? z : { ...z, hidden: true }))} /> Auf den Karten im Spiel zeigen</label>
            <div className="muted world-id">Id für Blueprints: <code>{selected.id}</code></div>
            {isEditable(selected) && <div className="muted world-id">Punkte ziehen, kleine Punkte fügen neue ein, Doppelklick entfernt einen.</div>}
            <div className="world-actions">
              <button className="ghost small" onClick={() => show(selected.polygons)}>Zeigen</button>
              <button className="ghost small danger" onClick={() => remove(selected)}>Entfernen</button>
            </div>
          </section>
        )}

        {here && !draft && (
          <section>
            <div className="section-title">Seegebiete an dieser Stelle</div>
            {here.areas.length ? <ul className="area-list">{here.areas.map(areaRow)}</ul> : <p className="muted">Hier gibt es kein benanntes Seegebiet. Zeichne eine eigene Zone.</p>}
          </section>
        )}

        <section>
          <div className="section-title">Seegebiet suchen</div>
          <input type="search" value={filter} placeholder="Nordsee, Karibik …" aria-label="Seegebiet suchen" onChange={(e) => setFilter(e.target.value)} />
          {query && (matches.length ? <ul className="area-list">{matches.map(areaRow)}</ul> : <p className="muted">Kein Seegebiet mit diesem Namen.</p>)}
        </section>

        {!draft && (
          <section className="world-random">
            <div className="section-title">Zufällig verteilen</div>
            <span className="side-buttons" role="group" aria-label="Wo Zufallszonen liegen">
              {(Object.keys(RANDOM_MODES) as RandomMode[]).map((m) => (
                <button key={m} className={randomMode === m ? 'active' : ''} aria-pressed={randomMode === m} onClick={() => setRandomMode(m)}>{RANDOM_MODES[m]}</button>
              ))}
            </span>
            <div className="random-counts">
              {SIDES.map((s) => (
                <label key={s}>
                  <span style={{ color: SIDE_COLOR[s] }}>{SIDE_LABEL[s]}</span>
                  <input type="number" min={0} max={MAX_RANDOM} value={counts[s]} onChange={(e) => setCounts({ ...counts, [s]: Math.max(0, Math.min(MAX_RANDOM, Math.floor(Number(e.target.value)) || 0)) })} />
                </label>
              ))}
            </div>
            {randomMode === 'free' && <span className="side-buttons" role="group" aria-label="Größe der Zufallszonen">
              {(Object.keys(RANDOM_SIZES) as RandomSize[]).map((k) => (
                <button key={k} className={randomSize === k ? 'active' : ''} aria-pressed={randomSize === k} onClick={() => setRandomSize(k)}>{RANDOM_SIZES[k].label}</button>
              ))}
            </span>}
            <div className="world-actions">
              <button className="small" disabled={!data || !wanted || scattering} onClick={() => void scatter()}>{scattering ? 'Wird berechnet …' : randomCount ? 'Neu verteilen' : 'Verteilen'}</button>
              {randomCount > 0 && <button className="ghost small danger" onClick={() => { change(zones.filter((z) => !isRandomZone(z))); select(null); }}>Zufallszonen entfernen</button>}
            </div>
            <p className="muted">{randomMode === 'cover' ? 'Alle Zonen zusammen bedecken das ganze Wasser der Welt und schließen aneinander an. Neutral ist, was weder freundlich noch feindlich ist.' : 'Im sichtbaren Ausschnitt, nur auf See.'} {randomCount ? 'Neu verteilen ersetzt nur Zufallszonen, die du nicht geändert hast.' : 'Eigene Zonen bleiben frei.'}</p>
          </section>
        )}

        <section className="world-zones">
          <div className="section-title">Zonen ({zones.length})</div>
          {zones.length ? (
            <ul className="zone-list">
              {zones.map((z) => (
                <li key={z.id}>
                  <button className={`zone-item ${z.id === selectedId ? 'active' : ''}`} onClick={() => { select(z); setPicked(null); show(z.polygons); }}>
                    <i style={{ background: zoneColor(z) }} />
                    <span>{z.name || z.id}</span>
                    <span className="muted">{zoneSummary(z)}</span>
                  </button>
                </li>
              ))}
            </ul>
          ) : <p className="muted">Noch keine. Klick ein Seegebiet auf der Karte an und wähl eine Seite, oder zeichne eine eigene Zone.</p>}
        </section>

        <div className="world-foot">
          {store.available ? (
            <>
              <button className="primary" disabled={store.saved} onClick={() => void store.save()}>{store.saved ? 'Im Projekt gespeichert' : 'Im Projekt speichern'}</button>
              <div className="muted world-id">{store.path}</div>
            </>
          ) : <p className="muted">Ohne Verbindung zum Editor: Datei speichern und als <code>Content/WorldMap/WorldZones.json</code> ins Projekt legen.</p>}
          <div className="world-actions">
            <button className="ghost small" onClick={() => zonesInput.current?.click()}>Datei öffnen</button>
            <button className="ghost small" disabled={!zones.length} onClick={() => download('WorldZones.json', zonesText(zones), 'application/json')}>Als Datei speichern</button>
            <button className="ghost small" onClick={() => packInput.current?.click()} title="Kartenpaket (*.bcsmap) zum Zeichnen anzeigen, z. B. Content/WorldMap/World.bcsmap aus dem Projekt. Jede Größe geht">Kartenpaket öffnen</button>
          </div>
          <p className="muted">
            {fine.opening ? 'Die genaue Karte aus dem Projekt wird geladen …'
              : fine.map ? `Küsten wie im Spiel: ${fine.name}.`
              : fine.outdated ? 'Grobe Karte. Für die Küsten wie im Spiel das Plugin BaseClassStudio im Projekt aktualisieren oder das Kartenpaket von Hand öffnen.'
              : 'Grobe Karte. Mit Verbindung zum Editor kommt die genaue von selbst aus dem Projekt.'}
          </p>
          <p className="muted world-credit">{(map?.info.sources ?? []).map((s) => s.attribution).join(', ')}</p>
        </div>
        <input ref={zonesInput} type="file" accept=".json" hidden onChange={async (e) => {
          const file = e.target.files?.[0];
          e.target.value = '';
          if (!file) return;
          try {
            const read = parseZones(await file.text()).zones;
            change(read);
            select(null);
            dispatch({ type: 'toast', kind: 'info', text: `${read.length} Zonen aus ${file.name} geladen. Rückgängig holt die vorigen zurück.` });
          } catch (err) { fail(err); }
        }} />
        <input ref={packInput} type="file" accept=".bcsmap" hidden onChange={async (e) => {
          const file = e.target.files?.[0];
          e.target.value = '';
          if (!file) return;
          try {
            const opened = await fine.openFile(file);
            dispatch({ type: 'toast', kind: 'info', text: `${file.name} geöffnet, Küsten bis Stufe ${opened.maxStage}.` });
          } catch (err) { fail(err); }
        }} />
      </aside>
    </div>
  );
}
