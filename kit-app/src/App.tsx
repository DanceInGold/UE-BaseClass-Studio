import { useCallback, useEffect, useRef, useState } from 'react';
import { backend, isDesktop, listBuiltins, ownHouseId, type Entry, type Project } from './backend.js';
import { KitView } from './KitView.js';
import { Library } from './Library.js';
import { addMaterials, MaterialView, replaceTextures } from './Materials.js';
import { lookOf, shelve } from './painted.js';

/** Wie oft die App nachsieht, ob Blender etwas übergeben hat. */
const LOOK = 1500;
const PROJECT_KEY = 'bcs.kits.project.v1';
export const BLENDER_KEY = 'bcs.kits.blender.v1';

export function remember(key: string, value?: string): string {
  try {
    if (value !== undefined) localStorage.setItem(key, value);
    return localStorage.getItem(key) ?? '';
  } catch {
    return value ?? '';
  }
}

export interface Note {
  text: string;
  bad?: boolean;
}

export const nameOf = (entry: Entry): string => {
  const text = JSON.parse(entry.text) as { name?: string; building?: string };
  const name = text.name || text.building || entry.id;
  // Eingebaute heißen wie der Bausatz, der aus ihnen wird: ohne Leerzeichen und Umlaute
  return entry.kind === 'builtin' ? name.replace(/_/g, ' ').replace('Buero', 'Büro') : name;
};

export function App() {
  const [project, setProject] = useState<Project | null>(null);
  const [asking, setAsking] = useState<string | null>(null);
  const [entries, setEntries] = useState<Entry[]>([]);
  const [builtins, setBuiltins] = useState<Entry[]>([]);
  const [open, setOpen] = useState<string | null>(null);
  const [note, setNote] = useState<Note | null>(null);
  const stamps = useRef(new Map<string, string>());

  const say = useCallback((text: string, bad = false) => setNote({ text, bad }), []);
  /** Führt etwas aus und zeigt, wenn es nicht ging. */
  const attempt = useCallback(async <T,>(work: () => Promise<T>): Promise<T | undefined> => {
    try {
      return await work();
    } catch (e) {
      say((e as Error).message, true);
      return undefined;
    }
  }, [say]);

  const choose = useCallback(async (path: string) => {
    try {
      const found = await backend.openProject(path);
      if (isDesktop) remember(PROJECT_KEY, found.dir);
      stamps.current.clear();
      setEntries([]);
      setOpen(null);
      setProject(found);
      setAsking(null);
      return null;
    } catch (e) {
      return (e as Error).message;
    }
  }, []);

  useEffect(() => {
    void attempt(async () => setBuiltins(await listBuiltins()));
    void (async () => {
      for (const path of [await backend.startProject().catch(() => null), remember(PROJECT_KEY)]) if (path && !(await choose(path))) return;
      setAsking('');
    })();
  }, [attempt, choose]);

  const refresh = useCallback(async () => {
    if (!project) return;
    const found = await backend.list(project.dir);
    for (const entry of found) {
      const before = stamps.current.get(entry.id);
      if (entry.kind !== 'material' && before && before !== entry.stamp) say(`${nameOf(entry)}: neue Module aus Blender sind da.`);
      stamps.current.set(entry.id, entry.stamp);
    }
    shelve(project.dir, found.filter((entry) => entry.kind === 'material'));
    for (const entry of found) entry.stamp = lookOf(entry);
    // Gleiches gleich lassen, damit nichts neu zeichnet
    setEntries((known) => (JSON.stringify(known) === JSON.stringify(found) ? known : found));
  }, [project, say]);

  useEffect(() => {
    if (!project) return;
    let stop = false;
    let timer: ReturnType<typeof setTimeout>;
    const look = async () => {
      try {
        await refresh();
      } catch (e) {
        if (!stop) say((e as Error).message, true);
      }
      if (!stop) timer = setTimeout(look, LOOK);
    };
    void look();
    return () => {
      stop = true;
      clearTimeout(timer);
    };
  }, [project, refresh, say]);

  useEffect(() => {
    if (!note || note.bad) return;
    const timer = setTimeout(() => setNote(null), 5000);
    return () => clearTimeout(timer);
  }, [note]);

  const all = [...entries, ...builtins];
  const materials = entries.filter((one) => one.kind === 'material');
  const entry = open ? all.find((known) => known.id === open) : undefined;

  /** Bilder aus Substance Painter, gewählt oder auf das Fenster gezogen. */
  const takeFiles = (files: File[]) => attempt(async () => {
    if (!project || !files.length) return;
    if (entry?.kind === 'material') {
      await replaceTextures(project.dir, entry, files);
      await refresh();
      return;
    }
    const ids = await addMaterials(project.dir, files);
    await refresh();
    const names = ids.map((id) => id.split('/')[1]).join(', ');
    say(entry ? `${names} ist angelegt und steht jetzt unter Materialien zur Auswahl.` : `Angelegt: ${names}`);
    if (!entry && ids.length === 1) setOpen(ids[0]!);
  });

  return (
    <div className="app" onDragOver={(e) => e.preventDefault()} onDrop={(e) => { e.preventDefault(); void takeFiles([...e.dataTransfer.files]); }}>
      <header className="topbar">
        <div className="brand"><span className="logo" aria-hidden="true">◫</span> Gebäude-Studio</div>
        <nav className="crumbs" aria-label="Pfad">
          <button className="link" onClick={() => setOpen(null)} disabled={!entry}>Bibliothek</button>
          {entry && <><span aria-hidden="true">›</span><strong>{nameOf(entry)}</strong></>}
        </nav>
        <span className="spacer" />
        <button className="ghost small" onClick={() => setAsking(project?.dir ?? '')} title={project?.dir}>{project ? project.name : 'Kein Projekt'} ⚙</button>
      </header>
      {entry?.kind === 'material' ? (
        <MaterialView key={entry.id} project={project?.dir ?? ''} entry={entry} entries={entries} attempt={attempt} say={say} refresh={refresh} onOpen={setOpen} />
      ) : entry ? (
        <KitView key={entry.id} project={project?.dir ?? ''} entry={entry} taken={entries.map((one) => one.id)} attempt={attempt} say={say} refresh={refresh} onOpen={setOpen} materials={materials} onFiles={(files) => void takeFiles(files)} />
      ) : (
        <Library project={project?.dir ?? ''} entries={entries} builtins={builtins.filter((one) => one.kind !== 'known' || !entries.some((own) => own.id === ownHouseId(one.id)))} onOpen={setOpen} onFiles={(files) => void takeFiles(files)} />
      )}
      {asking !== null && <Settings start={asking} canClose={!!project} onChoose={choose} onClose={() => setAsking(null)} />}
      {note && (
        <div className={note.bad ? 'toast bad' : 'toast'} role="status">
          <span>{note.text}</span>
          <button className="icon" onClick={() => setNote(null)} aria-label="Schließen">×</button>
        </div>
      )}
    </div>
  );
}

function Settings({ start, canClose, onChoose, onClose }: { start: string; canClose: boolean; onChoose: (path: string) => Promise<string | null>; onClose: () => void }) {
  const [path, setPath] = useState(start);
  const [blender, setBlender] = useState(() => remember(BLENDER_KEY));
  const [problem, setProblem] = useState<string | null>(null);
  return (
    <div className="veil" onKeyDown={(e) => e.key === 'Escape' && canClose && onClose()}>
      <form
        className="dialog"
        role="dialog"
        aria-label="Einstellungen"
        onSubmit={(e) => {
          e.preventDefault();
          remember(BLENDER_KEY, blender.trim());
          void onChoose(path).then(setProblem);
        }}
      >
        <h2>Welches Unreal-Projekt?</h2>
        <label>Projektordner oder .uproject-Datei
          <input autoFocus value={path} onChange={(e) => setPath(e.target.value)} placeholder="…/ShipTest/ShipTest.uproject" spellCheck={false} />
        </label>
        <label>Blender <span className="muted">(leer: wird gesucht)</span>
          <input value={blender} onChange={(e) => setBlender(e.target.value)} placeholder="Nur, wenn es nicht von allein gefunden wird" spellCheck={false} />
        </label>
        {problem && <p className="problem">{problem}</p>}
        <div className="row end">
          {canClose && <button type="button" onClick={onClose}>Abbrechen</button>}
          <button className="primary" disabled={!path.trim()}>Öffnen</button>
        </div>
      </form>
    </div>
  );
}

