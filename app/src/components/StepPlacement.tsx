import { classNames, placementTargets, plannedBlueprints, togglePlacement, type ClassSpec } from '@bcs/core';
import { useStudio } from '../context';
import { TargetFolderCard } from './TargetFolder';

type Kind = 'component' | 'widget' | 'actor';
const kindOf = (spec: ClassSpec): Kind => (spec.baseType === 'UserWidget' ? 'widget' : spec.baseType === 'Actor' || spec.baseType === 'Pawn' || spec.baseType === 'Character' ? 'actor' : 'component');

/** So zeigt Unreal eine Klasse in Menüs: ohne Endung „Component“ und mit Leerzeichen, z. B. „Ship Detection“. */
function editorName(name: string): string {
  return name.replace(/Component$/, '').replace(/([a-z0-9])([A-Z])/g, '$1 $2');
}

const INTRO: Record<Kind, string> = {
  component: 'Wähle die Blueprints, an denen das Component hängen soll.',
  widget: 'Wähle die Widget-Blueprints, die von dieser Klasse erben sollen.',
  actor: '',
};

/** Schritt 4: Zielordner im Modul und die Blueprints, in denen die Klasse verwendet wird (FR-A04). */
export function StepPlacement() {
  const { spec, workspace, update, dispatch, classIssues } = useStudio();
  if (!spec) return null;
  const names = classNames(spec.name, spec.baseType);
  const kind = kindOf(spec);
  const targets = placementTargets(spec, workspace ?? undefined);
  const planned = plannedBlueprints(spec);
  const missing = planned.filter((path) => !targets.some((t) => t.path === path));
  const todo = targets.filter((t) => planned.includes(t.path) && !t.present);
  const issues = classIssues.filter((i) => i.code === 'placement');
  const nameOf = (path: string) => path.slice(path.lastIndexOf('/') + 1);

  return (
    <div className="step">
      <TargetFolderCard />

      <section className="card">
        <h2>Wo wird {names.user} verwendet?</h2>
        {kind === 'actor' ? (
          <>
            <p className="muted">
              Ein Actor wird nicht in einen Blueprint eingehängt. Du ziehst <code>{names.user}</code> direkt ins Level oder legst einen Blueprint an, der davon erbt:
            </p>
            <ol className="howto">
              <li>Im Content Browser: Rechtsklick, „Blueprint Class“.</li>
              <li>Unter „All Classes“ nach <code>{spec.name}</code> suchen und als Elternklasse wählen.</li>
            </ol>
          </>
        ) : (
          <>
            <p className="muted">{INTRO[kind]} Die Auswahl wird im Arbeitsstand gespeichert und ändert den erzeugten Code nicht.</p>
            {!workspace && <div className="issue info">Kein Workspace geladen. Mit dem Editor verbinden oder einen Schnappschuss laden, dann erscheinen hier die Blueprints des Projekts.</div>}
            {workspace && targets.length === 0 && (
              <div className="issue info">{kind === 'widget' ? 'Das Projekt hat noch keine Widget-Blueprints.' : 'Das Projekt hat noch keine Actor-Blueprints.'}</div>
            )}
            {(targets.length > 0 || missing.length > 0) && (
              <ul className="place-list">
                {targets.map((t) => (
                  <li key={t.path}>
                    <label className="place-item">
                      <input type="checkbox" checked={planned.includes(t.path)} onChange={(e) => update(togglePlacement(spec, t.path, e.target.checked))} />
                      <span className="place-name">{t.name}</span>
                      <span className="place-meta">{t.path} · erbt von {t.parent || 'unbekannt'}</span>
                      {t.present && <span className="place-state ok">{kind === 'widget' ? 'erbt schon davon' : 'hängt schon dran'}</span>}
                    </label>
                  </li>
                ))}
                {missing.map((path) => (
                  <li key={path}>
                    <label className="place-item">
                      <input type="checkbox" checked onChange={() => update(togglePlacement(spec, path, false))} />
                      <span className="place-name">{nameOf(path)}</span>
                      <span className="place-meta">{path}</span>
                      <span className="place-state warn">nicht im Workspace</span>
                    </label>
                  </li>
                ))}
              </ul>
            )}
            {issues.map((i, k) => <div key={k} className={`issue ${i.severity}`}>{i.message}</div>)}
          </>
        )}
      </section>

      {kind !== 'actor' && todo.length > 0 && (
        <section className="card">
          <h2>So hängst du es ein</h2>
          <p className="muted">
            Erst die Dateien schreiben und das Projekt bauen, dann kennt der Editor die Klasse. Das Einhängen selbst ist bis Meilenstein 3 Handarbeit, danach übernimmt es das Plugin.
          </p>
          {todo.map((t) => (
            <div key={t.path} className="howto-block">
              <div className="howto-title">{t.name}</div>
              {kind === 'component' ? (
                <ol className="howto">
                  <li><code>{t.name}</code> im Editor öffnen.</li>
                  <li>Im Fenster „Components“ auf „Add“ klicken und nach „{editorName(spec.name)}“ suchen.</li>
                  <li>Kompilieren und speichern.</li>
                </ol>
              ) : (
                <ol className="howto">
                  <li><code>{t.name}</code> im Editor öffnen und oben rechts auf „Graph“ wechseln.</li>
                  <li>„Class Settings“ öffnen und unter „Parent Class“ <code>{spec.name}</code> wählen.</li>
                  <li>Kompilieren und speichern.</li>
                </ol>
              )}
            </div>
          ))}
        </section>
      )}

      <div className="step-actions">
        <button className="ghost" onClick={() => dispatch({ type: 'step', step: 'interfaces' })}>Zurück</button>
        <span className="spacer" />
        <button className="primary" onClick={() => dispatch({ type: 'step', step: 'code' })}>Weiter zum Code</button>
      </div>
    </div>
  );
}
