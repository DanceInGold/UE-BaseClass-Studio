import { createZip } from '@bcs/core';
import { useStudio } from '../context';
import { download } from '../util';
import { FileViewer } from './FileViewer';

export function StepCode() {
  const { spec, result, project, classIssues, dispatch } = useStudio();
  if (!spec) return null;
  const files = result.files.filter((f) => f.className === spec.name || !f.className);
  const errors = result.issues.filter((i) => i.severity === 'error').length;
  const stale = classIssues.filter((i) => i.code === 'unknown-param').length;

  return (
    <div className="step">
      <section className="card">
        <h2>Dateien für {spec.name}</h2>
        <p className="muted">
          Dateien unter <code>Generated/</code> erzeugt das Tool bei jedem Generieren neu. Die eigene Klasse legt es nur einmal an, danach gehört sie dir.
          Im Schritt „Schreiben“ landen sie direkt im Unreal-Projekt, sobald die App mit dem Editor verbunden ist.
        </p>
        {classIssues.length > 0 && (
          <div className="issue-list">
            {classIssues.filter((i) => i.code !== 'unknown-param').map((i, k) => <div key={k} className={`issue ${i.severity}`}>{i.message}</div>)}
            {stale > 0 && (
              <div className="issue warning">
                {stale === 1 ? '1 veralteter Parameter wird' : `${stale} veraltete Parameter werden`} ignoriert.{' '}
                <button className="link" onClick={() => dispatch({ type: 'step', step: 'features' })}>Unter Funktionen entfernen →</button>
              </div>
            )}
          </div>
        )}
        <FileViewer files={files} />
      </section>
      <section className="card">
        <h2>Export</h2>
        <p className="muted">Alle {project.classes.length} Klassen mit gemeinsamem Header als ZIP. Entpacken in den Zielordner des Moduls, z. B. <code>Source/{project.module}/Systems/</code>.</p>
        {errors > 0 && <div className="issue warning">Das Projekt hat noch {errors} Fehler. Der Code wird so wahrscheinlich nicht kompilieren.</div>}
        <div className="step-actions">
          <button onClick={() => download(`${project.module}-BaseClasses.zip`, createZip(result.files.map((f) => ({ path: f.path, content: f.content }))), 'application/zip')}>
            Alle Dateien als ZIP
          </button>
          <span className="spacer" />
          <button className="ghost" onClick={() => dispatch({ type: 'step', step: 'placement' })}>Zurück</button>
          <button className="primary" onClick={() => dispatch({ type: 'step', step: 'write' })}>Weiter: Schreiben</button>
        </div>
      </section>
    </div>
  );
}
