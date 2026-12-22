import { availability, classMultiplayer, disableFeature, enableFeature, missingStandardFeatures, removeUnknownParams, resolvedParams, setParam, unknownParams, type FeatureAvailability } from '@bcs/core';
import { useStudio } from '../context';
import { workspaceTags } from '../data';
import { MpBadge } from './Badges';
import { ParamField } from './ParamField';
import { FLIGHT_PROFILE_KEYS, FlightProfile } from './FlightProfile';

const EDITOR_KEYS: Record<string, readonly string[]> = { flugprofil: FLIGHT_PROFILE_KEYS };

const STEP3_PARAMS = new Set(['quelle', 'felder', 'wert']);

export function StepFeatures() {
  const { catalog, spec, update, dispatch, workspace, classIssues } = useStudio();
  if (!spec) return null;
  const preset = catalog.presetById.get(spec.preset)!;
  const list = availability(catalog, spec);
  const missing = new Set(missingStandardFeatures(catalog, spec).map((f) => f.id));
  const labels = Object.fromEntries(catalog.features.map((f) => [f.id, f.label]));
  const tags = workspaceTags(workspace);
  const mp = classMultiplayer(catalog, spec);

  const toggle = (a: FeatureAvailability) => {
    const r = a.active ? disableFeature(catalog, spec, a.feature.id) : enableFeature(catalog, spec, a.feature.id);
    if (r.blocked) dispatch({ type: 'toast', kind: 'error', text: r.blocked });
    else update(r.spec, r.changes);
  };

  const groups: { title: string; hint: string; items: FeatureAvailability[] }[] = [
    { title: 'Systembasis', hint: 'Zustand, Energie und Schaden für jedes Schiffssystem.', items: list.filter((a) => a.feature.gruppe === 'system') },
    { title: `Thema: ${preset.label}`, hint: preset.beschreibung, items: list.filter((a) => a.feature.gruppe === 'thema') },
    { title: 'Allgemeine Bausteine', hint: 'In jedem Preset nutzbar, soweit der Grundtyp passt.', items: list.filter((a) => a.feature.gruppe === 'allgemein') },
  ];

  return (
    <div className="step">
      <div className="step-summary">
        <span>{Object.keys(spec.features).length} Funktionen aktiv</span>
        <MpBadge mp={mp} />
        {mp.limitedBy.length > 0 && <span className="muted">wegen {mp.limitedBy.map((id) => labels[id]).join(', ')}</span>}
      </div>
      {groups.map((g) => g.items.length > 0 && (
        <section key={g.title} className="card">
          <h2>{g.title}</h2>
          <p className="muted">{g.hint}</p>
          <ul className="features">
            {g.items.map((a) => {
              const f = a.feature;
              const recommended = preset.empfohleneModule?.includes(f.id) && !a.active;
              const standardOff = missing.has(f.id);
              const params = resolvedParams(f, spec.features[f.id]);
              const inEditor = f.editor ? EDITOR_KEYS[f.editor] ?? [] : [];
              const editable = f.parameter.filter((p) => !STEP3_PARAMS.has(p.typ) && !inEditor.includes(p.key) && (!p.sichtbarWenn || params[p.sichtbarWenn.param] === p.sichtbarWenn.gleich));
              const special = f.parameter.some((p) => STEP3_PARAMS.has(p.typ));
              const issues = classIssues.filter((i) => i.featureId === f.id && i.code !== 'unknown-param');
              const stale = unknownParams(catalog, spec, f.id).map((u) => u.key);
              return (
                <li key={f.id} className={`feature ${a.active ? 'on' : ''} ${a.available ? '' : 'locked'}`}>
                  <div className="feature-head">
                    <label className="switch">
                      <input type="checkbox" checked={a.active} disabled={!a.available && !a.active} onChange={() => toggle(a)} aria-label={f.label} />
                      <span className="slider" />
                    </label>
                    <div className="feature-text">
                      <div className="feature-title">
                        {f.label}
                        {standardOff && <span className="chip accent" title="Neue Klassen mit diesem Preset haben den Baustein von selbst an, hier ist er aus.">Standard, hier aus</span>}
                        {recommended && <span className="chip accent">empfohlen</span>}
                        <MpBadge mp={f.multiplayer} compact />
                      </div>
                      <div className="feature-desc">{f.beschreibung}</div>
                      {a.lockedReason && <div className="feature-lock">Gesperrt: {a.lockedReason}</div>}
                      {f.benoetigt.length > 0 && a.available && (
                        <div className="feature-deps">benötigt {f.benoetigt.map((d) => labels[d]).join(', ')}</div>
                      )}
                      {a.active && a.requiredBy.length > 0 && (
                        <div className="feature-deps">wird gebraucht von {a.requiredBy.map((d) => labels[d]).join(', ')}</div>
                      )}
                    </div>
                  </div>
                  {a.active && f.editor === 'flugprofil' && (
                    <FlightProfile values={params} onChange={(key, v) => update(setParam(spec, f.id, key, v))} />
                  )}
                  {a.active && (editable.length > 0 || special) && (
                    <div className="params">
                      {editable.map((p) => (
                        <ParamField
                          key={p.key}
                          id={`${f.id}-${p.key}`}
                          def={p}
                          value={params[p.key]!}
                          tags={tags}
                          onChange={(v) => update(setParam(spec, f.id, p.key, v))}
                        />
                      ))}
                      {special && (
                        <button className="link" onClick={() => dispatch({ type: 'step', step: 'interfaces' })}>Quelle und Werte in Schritt 3 einstellen →</button>
                      )}
                    </div>
                  )}
                  {a.active && issues.map((i, k) => <div key={k} className={`issue ${i.severity}`}>{i.message}</div>)}
                  {stale.length > 0 && (
                    <div className="issue warning stale-params">
                      <span>
                        {stale.length === 1 ? '1 veralteter Parameter wird' : `${stale.length} veraltete Parameter werden`} ignoriert: {stale.join(', ')}. Der Baustein kennt sie nicht mehr, sie wirken nicht auf den Code.
                      </span>
                      <button type="button" onClick={() => update(removeUnknownParams(catalog, spec, f.id))}>Veraltete Parameter entfernen</button>
                    </div>
                  )}
                </li>
              );
            })}
          </ul>
        </section>
      ))}
      <div className="step-actions">
        <button className="ghost" onClick={() => dispatch({ type: 'step', step: 'class' })}>Zurück</button>
        <span className="spacer" />
        <button className="primary" onClick={() => dispatch({ type: 'step', step: 'interfaces' })}>Weiter zu Schnittstellen</button>
      </div>
    </div>
  );
}
