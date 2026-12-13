import { useMemo, useState } from 'react';
import {
  TERMINAL_CONTENT_TYPES,
  TERMINAL_LAYOUTS,
  TERMINAL_SLOTS,
  planTerminalWindows,
  terminalContentsOf,
  terminalStarterClasses,
} from '@bcs/core';
import { useStudio } from '../context';

/** Knopf „Terminal mit Standardinhalten“: legt die Inhaltsklassen in einem Rutsch an, jeder Typ abwählbar. */
export function TerminalStarter() {
  const { catalog, project, dispatch } = useStudio();
  const [picked, setPicked] = useState<string[]>(() => TERMINAL_CONTENT_TYPES.filter((t) => t.standard).map((t) => t.feature));
  const plan = useMemo(() => terminalStarterClasses(catalog, project, picked), [catalog, project, picked]);
  const toggle = (feature: string) => setPicked((p) => (p.includes(feature) ? p.filter((f) => f !== feature) : [...p, feature]));
  const present = new Set(terminalContentsOf(project).map((c) => c.type.feature));

  const add = () => {
    if (!plan.classes.length) return;
    dispatch({ type: 'addClasses', specs: plan.classes });
    dispatch({ type: 'toast', kind: 'info', text: `${plan.classes.length} Klasse${plan.classes.length > 1 ? 'n' : ''} angelegt: ${plan.classes.map((c) => c.name).join(', ')}. Einzeln entfernbar, bevor du schreibst.` });
  };

  return (
    <section className="card">
      <h2>Terminal mit Standardinhalten</h2>
      <p className="muted">
        Legt pro gewähltem Inhaltstyp eine Klasse mit dem Preset Terminal-Inhalt an, dazu das Terminal, falls es noch keins gibt. Typen, die das Projekt schon hat, werden übersprungen.
      </p>
      <fieldset className="fields-pick" aria-label="Inhalte für den Schnellstart">
        <legend>Inhalte</legend>
        {TERMINAL_CONTENT_TYPES.map((t) => (
          <label key={t.feature} className="check">
            <input type="checkbox" checked={picked.includes(t.feature)} onChange={() => toggle(t.feature)} />
            {t.label} <code>{t.className}</code>
            {present.has(t.feature) && <span className="chip">schon da</span>}
          </label>
        ))}
      </fieldset>
      <div className="step-actions terminal-kit-actions">
        <button className="primary" disabled={!plan.classes.length} onClick={add}>
          {plan.classes.length ? `${plan.classes.length} Klasse${plan.classes.length > 1 ? 'n' : ''} anlegen` : 'Alles schon da'}
        </button>
      </div>
    </section>
  );
}

/** Vorschau des Rasters: welche Inhalte in welchem Fenster stehen, mit Werten zum Eintragen in Windows. */
export function TerminalGridPreview() {
  const { project } = useStudio();
  const [layoutId, setLayoutId] = useState(TERMINAL_LAYOUTS[0]!.id);
  const contents = terminalContentsOf(project);
  const windows = planTerminalWindows(layoutId, contents);

  return (
    <section className="card">
      <h2>Fenster-Vorschau</h2>
      <p className="muted">
        So verteilt das Terminal die Inhalte dieses Projekts auf Standardpositionen. Die Fenster stehen im Details-Panel des Widget-Blueprints unter <code>Windows</code>, die Vorschau zeigt, was dort einzutragen ist. Als <code>Content</code> geht die Klasse selbst oder ein Widget-Blueprint davon.
      </p>
      <label className="field terminal-layout-pick">
        <span>Raster</span>
        <select value={layoutId} onChange={(e) => setLayoutId(e.target.value)} aria-label="Raster">
          {TERMINAL_LAYOUTS.map((l) => (
            <option key={l.id} value={l.id}>{l.label}</option>
          ))}
        </select>
      </label>
      <div className="terminal-grid" role="img" aria-label={`Raster ${windows.map((w) => `${w.slot}: ${w.tabs.join(', ') || 'leer'}`).join('; ')}`}>
        {windows.map((w) => {
          const a = TERMINAL_SLOTS[w.slot]!;
          return (
            <div
              key={w.slot}
              className="terminal-window"
              style={{ left: `${a.minX * 100}%`, top: `${a.minY * 100}%`, width: `${(a.maxX - a.minX) * 100}%`, height: `${(a.maxY - a.minY) * 100}%` }}
            >
              <div className="terminal-tabs">
                {w.tabs.length ? w.tabs.map((t, i) => <span key={i} className={i === 0 ? 'active' : ''}>{t}</span>) : <span>leer</span>}
              </div>
              <div className="terminal-slot">
                {w.slot} <kbd>{w.switchKey}</kbd>
              </div>
            </div>
          );
        })}
      </div>
      {contents.length === 0 ? (
        <p className="muted">Noch keine Inhalte im Projekt. Mit „Terminal mit Standardinhalten“ oben anlegen.</p>
      ) : (
        <ol className="terminal-plan">
          {windows.map((w) => (
            <li key={w.slot}>
              <code>Slot</code> {w.slot}, <code>Contents</code> {w.contents.join(', ')}, <code>SwitchKey</code> {w.switchKey}, <code>bShowTabs</code> {w.contents.length > 1 ? 'an' : 'aus'}
            </li>
          ))}
        </ol>
      )}
    </section>
  );
}
