import { targetDir, type Project } from '@bcs/core';
import { useStudio } from '../context';

/** Zielordner des Arbeitsstands im Modul, oder die Meldung, warum er ungültig ist. */
export function resolveTarget(project: Project): { dir: string | null; error: string | null } {
  try {
    return { dir: targetDir({ module: project.module, folder: project.folder ?? '' }), error: null };
  } catch (e) {
    return { dir: null, error: (e as Error).message };
  }
}

/** Warnung, wenn das Modul im verbundenen Projekt nicht vorkommt, mit den vorhandenen zur Auswahl. */
export function ModuleWarning() {
  const { project, bridge, dispatch } = useStudio();
  const { status, hello } = bridge.connection;
  if (status !== 'connected' || !hello || hello.modules.includes(project.module)) return null;
  return (
    <div className="issue warning">
      Das Modul <code>{project.module}</code> gibt es im verbundenen Projekt nicht. Vorhanden:{' '}
      {hello.modules.map((m) => <button key={m} className="link" onClick={() => dispatch({ type: 'setModule', module: m })}>{m}</button>)}
    </div>
  );
}

/** Modul und Ordner, in den alle Klassen des Arbeitsstands geschrieben werden (FR-G09). */
export function TargetFolderCard() {
  const { project, dispatch } = useStudio();
  const target = resolveTarget(project);
  return (
    <section className="card">
      <h2>Wohin kommen die Dateien?</h2>
      <p className="muted">Alle {project.classes.length} Klassen des Arbeitsstands landen im selben Ordner des Moduls. Der Ordner wird in der Projektdatei gespeichert.</p>
      <div className="field-row">
        <label className="field">
          Modul
          <input value={project.module} spellCheck={false} onChange={(e) => dispatch({ type: 'setModule', module: e.target.value.trim() })} />
        </label>
        <label className="field field-grow">
          Ordner im Modul
          <input value={project.folder ?? ''} spellCheck={false} placeholder="z. B. Systems" onChange={(e) => dispatch({ type: 'setFolder', folder: e.target.value.trim().replace(/\\/g, '/') })} />
        </label>
      </div>
      {target.dir && <p className="target-path">Zielordner: <code>{target.dir}/</code>{project.folder ? '' : ' (ohne Angabe direkt im Modulordner)'}</p>}
      {target.error && <div className="issue error">{target.error}</div>}
      <ModuleWarning />
    </section>
  );
}
