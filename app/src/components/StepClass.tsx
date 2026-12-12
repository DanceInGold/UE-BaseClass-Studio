import { BASE_INFO, BASE_TYPES, changePreset, checkClassName, classMultiplayer, classNames, createClass, setBaseType, availability, trackReplacement, type ClassSpec } from '@bcs/core';
import { useStudio } from '../context';
import { MpBadge } from './Badges';
import { TerminalGridPreview, TerminalStarter } from './TerminalKit';

const BASE_HINT: Record<string, string> = {
  Actor: 'Eigenständiges Objekt mit Position, z. B. eine Station.',
  Pawn: 'Steuerbares Objekt, das ein Controller übernehmen kann.',
  Character: 'Spielfigur mit Kapsel und Laufbewegung, z. B. eine Crew-Figur.',
  ActorComponent: 'Logik ohne Position, z. B. Energie oder Antrieb.',
  SceneComponent: 'Logik mit Position, z. B. Mast eines Erfassungssystems oder Turm.',
  UserWidget: 'Anzeige und HUD.',
};

export function StepClass() {
  const { catalog, spec, index, update, dispatch, project, workspace } = useStudio();
  if (!spec) return null;
  const own = classNames(spec.name, spec.baseType).user;
  const generated = new Set(project.classes.map((c) => classNames(c.name, c.baseType).user));
  // Ersetzen lässt sich jede vorhandene Klasse, die nicht gerade selbst in diesem Arbeitsstand erzeugt wird.
  const replaceable = (workspace?.cppClasses ?? []).filter((c) => c.name === spec.replaces || !generated.has(c.name) || (c.name === own && !c.bcsOwned));
  const replaced = workspace?.cppClasses.find((c) => c.name === spec.replaces);
  const setReplaces = (value: string) => {
    const { replaces: _old, ...rest } = spec;
    update(value ? { ...rest, replaces: value } : rest);
  };
  const rename = (next: ClassSpec) => update(trackReplacement(spec, next, workspace));
  const names = checkClassName(spec.name);
  const lostOnBase = (t: typeof spec.baseType) => Object.keys(spec.features).filter((id) => !catalog.featureById.get(id)?.grundtypen.includes(t));

  return (
    <div className="step">
      <section className="card">
        <h2>Name</h2>
        <div className="name-row">
          <span className="prefix" title="Präfix ergänzt das Tool">{BASE_INFO[spec.baseType].prefix}</span>
          <input
            className="name-input"
            value={spec.name}
            spellCheck={false}
            onChange={(e) => rename({ ...spec, name: e.target.value.trim() })}
            aria-label="Klassenname"
          />
        </div>
        <p className="muted">
          Erzeugt <code>{BASE_INFO[spec.baseType].prefix}{spec.name}Base</code> (gehört dem Tool) und einmalig <code>{BASE_INFO[spec.baseType].prefix}{spec.name}</code> (gehört dir).
        </p>
        {names.map((n, i) => <div key={i} className={`issue ${n.severity}`}>{n.message}</div>)}
      </section>

      <section className="card">
        <h2>Ersetzt vorhandene Klasse</h2>
        <p className="muted">
          Für eine Klasse, die im Projekt schon verwendet wird, etwa als Component in Blueprints. Beim Schreiben wandern ihre Dateien nach{' '}
          <code>Saved/BaseClassStudio/Replaced/</code>. Heißt die neue Klasse anders, trägt das Tool einen Core Redirect in{' '}
          <code>Config/DefaultEngine.ini</code> ein, damit die Blueprints auf <code>{own}</code> zeigen. Werte gleichnamiger Properties bleiben erhalten.
        </p>
        <label className="field">
          <span>Vorhandene Klasse</span>
          <select value={spec.replaces ?? ''} onChange={(e) => setReplaces(e.target.value)} aria-label="Ersetzt vorhandene Klasse">
            <option value="">Keine, neue Klasse</option>
            {spec.replaces && !replaced && <option value={spec.replaces}>{spec.replaces} (nicht im Workspace)</option>}
            {replaceable.map((c) => (
              <option key={c.name} value={c.name}>
                {c.name} · {c.kind}{c.bcsOwned ? ' · vom Tool angelegt' : ''}
              </option>
            ))}
          </select>
        </label>
        {!workspace && <p className="muted">Ohne Workspace kennt die App die Klassen im Projekt nicht. Mit dem Editor verbinden, dann erscheinen sie hier.</p>}
        {replaced && (
          <p className="muted">
            {replaced.header ? <>Liegt unter <code>{replaced.header}</code>. </> : null}
            {replaced.name.slice(1) === own.slice(1) && replaced.module === project.module ? 'Gleicher Name: Blueprints behalten die Klasse, ein Redirect ist nicht nötig.' : `Redirect: ${replaced.name} → ${own}.`}
          </p>
        )}
      </section>

      <section className="card">
        <h2>Preset</h2>
        <p className="muted">Ein Preset schlägt Grundtyp und Funktionen vor. Ein Wechsel setzt die Funktionen auf seine Standardauswahl.</p>
        <div className="preset-grid">
          {catalog.presets.map((p) => {
            const active = p.id === spec.preset;
            return (
              <button
                key={p.id}
                className={`preset-card ${active ? 'active' : ''}`}
                aria-pressed={active}
                onClick={() => {
                  if (active) return;
                  update(changePreset(catalog, spec, p.id));
                  dispatch({ type: 'toast', kind: 'info', text: `Preset ${p.label}: Grundtyp und Funktionen auf Standard gesetzt.` });
                }}
              >
                <span className="preset-title">{p.label}</span>
                <span className="preset-desc">{p.beschreibung}</span>
                <span className="preset-foot">
                  <span>{BASE_INFO[p.standardGrundtyp].label}</span>
                  <MpBadge mp={classMultiplayer(catalog, createClass(catalog, p.id))} compact />
                </span>
              </button>
            );
          })}
        </div>
      </section>

      <section className="card">
        <h2>Grundtyp</h2>
        <div className="base-grid">
          {BASE_TYPES.map((t) => {
            const lost = lostOnBase(t);
            const empty = availability(catalog, { ...spec, baseType: t, features: {} }).every((a) => a.lockedReason);
            return (
              <button
                key={t}
                className={`base-card ${t === spec.baseType ? 'active' : ''}`}
                aria-pressed={t === spec.baseType}
                disabled={empty}
                onClick={() => {
                  const r = setBaseType(catalog, spec, t);
                  update(trackReplacement(spec, r.spec, workspace), r.changes);
                }}
              >
                <span className="base-title">{BASE_INFO[t].label} <code>{BASE_INFO[t].cppClass}</code></span>
                <span className="base-desc">{BASE_HINT[t]}</span>
                {t !== spec.baseType && lost.length > 0 && (
                  <span className="base-warn">schaltet {lost.length} Funktion{lost.length > 1 ? 'en' : ''} ab</span>
                )}
              </button>
            );
          })}
        </div>
      </section>

      {spec.preset === 'terminal' && (
        <>
          <TerminalStarter />
          <TerminalGridPreview />
        </>
      )}

      <div className="step-actions">
        {project.classes.length > 1 && (
          <button className="danger ghost" onClick={() => dispatch({ type: 'removeClass', index })}>Klasse entfernen</button>
        )}
        <span className="spacer" />
        <button className="primary" onClick={() => dispatch({ type: 'step', step: 'features' })}>Weiter zu Funktionen</button>
      </div>
    </div>
  );
}
