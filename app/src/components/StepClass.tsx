import { BASE_INFO, BASE_TYPES, changePreset, checkClassName, classMultiplayer, createClass, setBaseType, availability } from '@bcs/core';
import { useStudio } from '../context';
import { MpBadge } from './Badges';

const BASE_HINT: Record<string, string> = {
  Actor: 'Eigenständiges Objekt mit Position, z. B. eine Station.',
  Pawn: 'Steuerbares Objekt, das ein Controller übernehmen kann.',
  Character: 'Spielfigur mit Kapsel und Laufbewegung, z. B. eine Crew-Figur.',
  ActorComponent: 'Logik ohne Position, z. B. Energie oder Antrieb.',
  SceneComponent: 'Logik mit Position, z. B. Mast eines Erfassungssystems oder Turm.',
  UserWidget: 'Anzeige und HUD.',
};

export function StepClass() {
  const { catalog, spec, index, update, dispatch, project } = useStudio();
  if (!spec) return null;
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
            onChange={(e) => update({ ...spec, name: e.target.value.trim() })}
            aria-label="Klassenname"
          />
        </div>
        <p className="muted">
          Erzeugt <code>{BASE_INFO[spec.baseType].prefix}{spec.name}Base</code> (gehört dem Tool) und einmalig <code>{BASE_INFO[spec.baseType].prefix}{spec.name}</code> (gehört dir).
        </p>
        {names.map((n, i) => <div key={i} className={`issue ${n.severity}`}>{n.message}</div>)}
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
                  update(r.spec, r.changes);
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
