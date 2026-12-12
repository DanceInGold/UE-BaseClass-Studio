import { useEffect, useRef, useState } from 'react';
import type { Project } from '@bcs/core';
import { useStudio } from '../context';
import { sampleProject } from '../data';
import { serializeProject, useProjectStore } from '../projectFile';

/** Projekte, zu denen in dieser Sitzung schon gefragt wurde. Nach einem Neustart des Editors nicht noch einmal fragen. */
const asked = new Set<string>();

interface Found {
  saved: Project;
  fileName: string;
  /** Der Arbeitsstand in der App ist ein anderer und würde ersetzt. */
  replaces: boolean;
}

/**
 * Schaut nach dem Verbinden einmal nach, ob im Projekt ein Arbeitsstand (.bcsproj) liegt, und fragt dann,
 * ob die Klassen nur aufgelistet oder gleich aktualisiert werden sollen. Ein abweichender Arbeitsstand in der App
 * wird nur nach dieser Frage ersetzt.
 */
export function ProjectFileSync() {
  const { project, dispatch, bridge } = useStudio();
  const store = useProjectStore();
  const current = useRef(project);
  current.current = project;
  const load = useRef(store.load);
  load.current = store.load;
  const checked = useRef(false);
  const [found, setFound] = useState<Found | null>(null);
  const projectDir = bridge.connection.hello?.projectDir ?? '';

  useEffect(() => {
    if (!store.available) {
      checked.current = false;
      setFound(null);
      return;
    }
    if (checked.current) return;
    checked.current = true;
    const fileName = store.fileName;
    void load.current().then(
      (saved) => {
        if (!saved) return;
        const same = serializeProject(saved) === serializeProject(current.current);
        const sample = serializeProject(current.current) === serializeProject(sampleProject);
        if (asked.has(projectDir)) {
          // Schon gefragt, z. B. vor dem Neustart des Editors: nur noch still nachziehen, nichts überschreiben.
          if (same) return;
          if (sample) dispatch({ type: 'loadProject', project: saved });
          else dispatch({ type: 'toast', kind: 'info', text: `Im Projekt liegt ein anderer Arbeitsstand (${fileName}). Über „Öffnen“ kannst du ihn laden.` });
          return;
        }
        asked.add(projectDir);
        if (!saved.classes.length) return;
        setFound({ saved, fileName, replaces: !same && !sample });
      },
      (e: unknown) => dispatch({ type: 'toast', kind: 'warn', text: `${fileName} im Projekt ist nicht lesbar: ${(e as Error).message}` }),
    );
  }, [store.available, store.fileName, projectDir, dispatch]);

  if (!found) return null;
  return <FoundDialog found={found} onClose={() => setFound(null)} />;
}

function FoundDialog({ found, onClose }: { found: Found; onClose: () => void }) {
  const { catalog, project, dispatch } = useStudio();
  const dialog = useRef<HTMLDialogElement>(null);
  useEffect(() => {
    const d = dialog.current;
    if (d && !d.open) d.showModal();
  }, []);

  const choose = (request: 'check' | 'update') => {
    if (serializeProject(found.saved) !== serializeProject(project)) {
      dispatch({ type: 'loadProject', project: found.saved });
      dispatch({ type: 'toast', kind: 'info', text: `${found.fileName} aus dem Projekt geladen: ${found.saved.classes.length} Klassen.` });
    }
    dispatch({ type: 'openOverview', request });
    onClose();
  };

  const { saved } = found;
  return (
    <dialog ref={dialog} className="dialog" onClose={onClose} onCancel={onClose} aria-labelledby="found-title">
      <h2 id="found-title">Arbeitsstand im Projekt gefunden</h2>
      <p>
        <code>{found.fileName}</code> beschreibt {saved.classes.length} {saved.classes.length === 1 ? 'Klasse' : 'Klassen'}:
      </p>
      <ul className="found-list">
        {saved.classes.slice(0, 10).map((c) => (
          <li key={c.name}>
            <strong>{c.name}</strong> <span className="muted">{catalog.presetById.get(c.preset)?.label ?? c.preset}</span>
          </li>
        ))}
        {saved.classes.length > 10 && <li className="muted">und {saved.classes.length - 10} weitere</li>}
      </ul>
      <p className="muted">
        Die App kann die Klassen in der Projektübersicht auflisten und zeigen, welche mit dem jetzigen Stand der Presets veraltet sind.
        Beim Aktualisieren siehst du vor dem Schreiben, welche Dateien sich ändern.
      </p>
      {found.replaces && (
        <div className="issue warning">
          Dein Arbeitsstand in der App weicht davon ab und wird ersetzt. Wenn du ihn behalten willst, wähle „Nicht laden“ und speichere ihn vorher.
        </div>
      )}
      <div className="step-actions">
        <button className="ghost" onClick={onClose}>{found.replaces ? 'Nicht laden' : 'Später'}</button>
        <span className="spacer" />
        <button className="ghost" onClick={() => choose('check')}>Nur auflisten</button>
        <button className="primary" onClick={() => choose('update')}>Auflisten und aktualisieren</button>
      </div>
    </dialog>
  );
}
