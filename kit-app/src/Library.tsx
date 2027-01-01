import { useMemo, useState } from 'react';
import { nameOf } from './App.js';
import type { Entry } from './backend.js';
import { parseKit } from './kitFile.js';
import { entryParts } from './kits.js';
import { describeMaterial, MaterialDrop } from './Materials.js';
import { labelOf, RULES, SLOT, slotOf, type KitType } from './rules.js';
import { Thumb } from './Thumb.js';

type Shelf = 'materials' | 'all' | 'own' | 'todo' | 'houses' | 'quays' | 'structures' | 'known' | 'builtin';
const SHELVES: [Shelf, string][] = [['all', 'Alles'], ['own', 'Eigene Bausätze'], ['todo', 'Noch nicht in Unreal'], ['houses', 'Einzelne Häuser'], ['structures', 'Hafen und Bauwerke'], ['quays', 'Kaimauern'], ['known', 'Bekannte Gebäude'], ['builtin', 'Eingebaute Teile'], ['materials', 'Materialien']];

const isType = (entry: Entry, type: KitType) => (entry.kind === 'kit' || entry.kind === 'builtin') && parseKit(entry.text).type === type;

const fits = (shelf: Shelf, entry: Entry): boolean =>
  shelf === 'materials' ? entry.kind === 'material' : entry.kind !== 'material' && fitsBuilding(shelf, entry);

const fitsBuilding = (shelf: Shelf, entry: Entry) =>
  shelf === 'all' || (shelf === 'own' ? entry.kind === 'kit' : shelf === 'todo' ? entry.unreal !== 'same' : shelf === 'houses' ? entry.kind === 'house' : shelf === 'quays' ? isType(entry, 'quay') : shelf === 'structures' ? isType(entry, 'structure') : entry.kind === shelf);

export function StateChip({ entry }: { entry: Entry }) {
  if (entry.kind === 'builtin') return <span className="chip">Eingebaut</span>;
  if (entry.kind === 'known') return <span className="chip">Echte Form</span>;
  if (entry.unreal === 'same') return <span className="chip ok">In Unreal</span>;
  return <span className="chip warn">{entry.unreal === 'missing' ? 'Nur hier' : 'Geändert'}</span>;
}

function describe(entry: Entry, all: Entry[]): string {
  if (entry.kind === 'material') return describeMaterial(entry, all);
  if (entry.kind === 'house') return 'Ersetzt ein echtes Haus';
  if (entry.kind === 'known') return 'Bekanntes Gebäude';
  const kit = parseKit(entry.text);
  const where = kit.type === 'quay' ? ['Kaimauer'] : kit.type === 'structure' ? [...new Set(kit.modules.map((module) => SLOT.get(slotOf(module))?.label ?? ''))] : kit.kinds.length ? kit.kinds.map((kind) => labelOf(RULES.kinds, kind)) : kit.regions.map((region) => labelOf(RULES.regions, region));
  return [`${kit.modules.length} ${kit.modules.length === 1 ? 'Modul' : 'Module'}`, entry.variants.length ? `${entry.variants.length} ${entry.variants.length === 1 ? 'Variante' : 'Varianten'}` : '', where.slice(0, 2).join(', ')].filter(Boolean).join(' · ');
}

/** Die Bibliothek wie ein Ordnerfenster: jede Kachel ein Gebäude in 3D. */
export function Library({ project, entries, builtins, onOpen, onFiles }: { project: string; entries: Entry[]; builtins: Entry[]; onOpen: (id: string) => void; onFiles: (files: File[]) => void }) {
  const [shelf, setShelf] = useState<Shelf>('all');
  const [search, setSearch] = useState('');
  const [size, setSize] = useState(210);
  const all = useMemo(() => [...entries, ...builtins], [entries, builtins]);
  const shown = all.filter((entry) => fits(shelf, entry) && `${nameOf(entry)} ${describe(entry, all)}`.toLowerCase().includes(search.trim().toLowerCase()));
  return (
    <div className="library">
      <aside className="side">
        {SHELVES.map(([id, label]) => (
          <button key={id} className={shelf === id ? 'shelf active' : 'shelf'} aria-pressed={shelf === id} onClick={() => setShelf(id)}>
            <span>{label}</span><span className="muted">{all.filter((entry) => fits(id, entry)).length}</span>
          </button>
        ))}
      </aside>
      <main className="shelf-view">
        <div className="tools">
          <input type="search" value={search} onChange={(e) => setSearch(e.target.value)} placeholder={shelf === 'materials' ? 'Suchen: Name' : 'Suchen: Name, Region oder Gebäudeart'} aria-label="Suchen" />
          <span className="spacer" />
          <label className="size">Größe <input type="range" min={140} max={380} step={10} value={size} onChange={(e) => setSize(Number(e.target.value))} /></label>
        </div>
        {shelf === 'materials' && <MaterialDrop onFiles={onFiles} />}
        {!shown.length && shelf !== 'materials' && <p className="empty">{search ? 'Nichts gefunden.' : shelf === 'own' || shelf === 'todo' ? 'Noch nichts hier. Öffne ein eingebautes Gebäude und ändere es, dann entsteht dein eigener Bausatz.' : 'Noch nichts hier.'}</p>}
        <div className="grid" style={{ gridTemplateColumns: `repeat(auto-fill, minmax(${size}px, 1fr))` }}>
          {shown.map((entry) => (
            <button key={entry.id} className="tile" onClick={() => onOpen(entry.id)}>
              <Thumb project={project} entry={entry} parts={() => entryParts(entry)} id={`${entry.text}|${size > 260}`} />
              <span className="tile-name">{nameOf(entry)}</span>
              <span className="tile-meta">{describe(entry, all)}</span>
              <StateChip entry={entry} />
            </button>
          ))}
        </div>
      </main>
    </div>
  );
}
