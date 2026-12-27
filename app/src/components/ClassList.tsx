import { useState } from 'react';
import { BASE_INFO, createClass } from '@bcs/core';
import { useStudio } from '../context';
import { IssueCount } from './Badges';
import type { View } from '../state';

export function ClassList({ view }: { view: View }) {
  const { catalog, project, index, result, dispatch } = useStudio();
  const [adding, setAdding] = useState(false);

  const addFrom = (presetId: string) => {
    const preset = catalog.presetById.get(presetId)!;
    const taken = new Set(project.classes.map((c) => c.name));
    let name = preset.beispielName ?? 'NewClass';
    for (let i = 2; taken.has(name); i++) name = `${preset.beispielName ?? 'NewClass'}${i}`;
    dispatch({ type: 'addClass', spec: createClass(catalog, presetId, name) });
    setAdding(false);
  };

  return (
    <nav className="classlist" aria-label="Klassen">
      <button className={`class-item graph-link ${view === 'graph' ? 'active' : ''}`} aria-pressed={view === 'graph'} onClick={() => dispatch({ type: 'view', view: view === 'graph' ? 'steps' : 'graph' })}>
        <span className="class-name">Graph</span>
        <span className="class-meta">Alle Klassen und wer von wem liest</span>
      </button>
      <button className={`class-item graph-link ${view === 'overview' ? 'active' : ''}`} aria-pressed={view === 'overview'} onClick={() => dispatch(view === 'overview' ? { type: 'view', view: 'steps' } : { type: 'openOverview', request: null })}>
        <span className="class-name">Projektübersicht</span>
        <span className="class-meta">Presets im Projekt, Status und Aktualisieren</span>
      </button>
      <button className={`class-item graph-link ${view === 'world' ? 'active' : ''}`} aria-pressed={view === 'world'} onClick={() => dispatch({ type: 'view', view: view === 'world' ? 'steps' : 'world' })}>
        <span className="class-name">Weltkarte</span>
        <span className="class-meta">Seegebiete und eigene Zonen freundlich oder feindlich machen</span>
      </button>
      <button className={`class-item graph-link ${view === 'living' ? 'active' : ''}`} aria-pressed={view === 'living'} onClick={() => dispatch({ type: 'view', view: view === 'living' ? 'steps' : 'living' })}>
        <span className="class-name">Lebendige Welt</span>
        <span className="class-meta">Sehen, was jeder Wert verändert, vom Himmel bis zum Schiff</span>
      </button>
      <div className="section-title">Klassen</div>
      <ul>
        {project.classes.map((c, i) => {
          const issues = result.issues.filter((x) => x.className === c.name);
          return (
            <li key={i}>
              <button className={`class-item ${i === index && view === 'steps' ? 'active' : ''}`} onClick={() => dispatch({ type: 'select', index: i })}>
                <span className="class-name">{BASE_INFO[c.baseType].prefix}{c.name}</span>
                <span className="class-meta">{catalog.presetById.get(c.preset)?.label ?? c.preset} · {BASE_INFO[c.baseType].label}</span>
                <IssueCount errors={issues.filter((x) => x.severity === 'error').length} warnings={issues.filter((x) => x.severity === 'warning').length} />
              </button>
            </li>
          );
        })}
      </ul>
      {adding ? (
        <div className="add-menu">
          <div className="hint">Neue Klasse aus Preset:</div>
          {catalog.presets.map((p) => (
            <button key={p.id} className="ghost" onClick={() => addFrom(p.id)}>{p.label}</button>
          ))}
          <button className="ghost subtle" onClick={() => setAdding(false)}>Abbrechen</button>
        </div>
      ) : (
        <button className="primary block" onClick={() => setAdding(true)}>+ Neue Klasse</button>
      )}
      <div className="classlist-foot">
        {result.issues.some((i) => !i.className) && (
          <div className="global-issues">
            {result.issues.filter((i) => !i.className).map((i, k) => <div key={k} className={`issue ${i.severity}`}>{i.message}</div>)}
          </div>
        )}
      </div>
    </nav>
  );
}
