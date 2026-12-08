import { classNames, classOutputs, enableFeature, listSources, listValueOptions, resolvedParams, setParam } from '@bcs/core';
import { useStudio } from '../context';
import { workspaceTags } from '../data';

/** Was der Nutzer nach dem Generieren noch selbst im Editor einstellen muss (FR-S03). */
function findHint(find: string, sourceIsActor: boolean, widget: boolean): string {
  if (find === 'class') {
    return sourceIsActor
      ? 'Sucht beim Start den einen Actor dieser Klasse im Level. Gibt es mehrere, gewinnt irgendeiner.'
      : 'Erzeugt die Eigenschaft „Source Actor Class“. Dort wählst du im Editor die Actor-Klasse, an der die Quelle hängt, zum Beispiel deinen Schiffs-Blueprint.';
  }
  if (find === 'reference') {
    return widget
      ? 'Erzeugt die Eigenschaft „Source Actor“. Sie erscheint beim Erzeugen des Widgets (Create Widget) als Eingang.'
      : 'Erzeugt die Eigenschaft „Source Actor“. Du setzt sie im Level an jeder platzierten Instanz auf den Actor, der die Quelle trägt.';
  }
  return '';
}

export function StepInterfaces() {
  const { catalog, project, spec, update, dispatch, workspace, classIssues } = useStudio();
  if (!spec) return null;
  const names = classNames(spec.name, spec.baseType);
  const outputs = classOutputs(catalog, project, spec.name);
  const readers = project.classes.filter((c) => c.features.consume?.source === `gen:${spec.name}`);
  const consume = catalog.featureById.get('consume')!;
  const decide = catalog.featureById.get('decide')!;
  const hasConsume = 'consume' in spec.features;
  const hasDecide = 'decide' in spec.features;
  const cp = resolvedParams(consume, spec.features.consume);
  const dp = resolvedParams(decide, spec.features.decide);
  const sources = listSources(catalog, project, spec.name, workspace ?? undefined);
  const source = sources.find((s) => s.key === cp.source);
  const values = listValueOptions(catalog, project, spec.name, workspace ?? undefined);
  const tags = workspaceTags(workspace);
  const set = (fid: string, key: string, v: string | number | string[]) => update(setParam(spec, fid, key, v));
  const turnOn = (id: string) => {
    const r = enableFeature(catalog, spec, id);
    if (r.blocked) dispatch({ type: 'toast', kind: 'error', text: r.blocked });
    else update(r.spec, r.changes);
  };
  const issuesOf = (id: string) => classIssues.filter((i) => i.featureId === id);

  return (
    <div className="step">
      <section className="card">
        <h2>Ausgaben dieser Klasse</h2>
        {spec.baseType === 'UserWidget' ? (
          <p className="muted">Widgets geben keine Werte aus, sie zeigen sie an.</p>
        ) : outputs.length === 0 ? (
          <p className="muted">Keine aktive Funktion liefert Werte. Sobald eine Funktion Ausgaben hat, entsteht automatisch eine Daten-Struct mit Event.</p>
        ) : (
          <>
            <p className="muted">
              Andere Klassen lesen diese Werte über <code>F{names.short}Data</code>, den Getter <code>GetData()</code> und das Event <code>On{names.short}DataChanged</code>. Es feuert nur bei Änderung.
            </p>
            <table className="outputs">
              <thead><tr><th>Wert</th><th>Typ</th><th>kommt von</th></tr></thead>
              <tbody>
                {outputs.map((o) => (
                  <tr key={o.name}><td><code>{o.name}</code></td><td><code>{o.type}</code></td><td>{catalog.featureById.get(o.featureId)?.label}</td></tr>
                ))}
              </tbody>
            </table>
            {readers.length > 0 && <p className="muted">Gelesen von: {readers.map((r) => r.name).join(', ')}</p>}
          </>
        )}
      </section>

      <section className="card">
        <h2>Werte lesen von …</h2>
        {!hasConsume ? (
          <div className="empty">
            <p className="muted">{consume.beschreibung}</p>
            <button className="primary" onClick={() => turnOn('consume')}>Einschalten</button>
          </div>
        ) : (
          <>
            <div className="params wide">
              <div className="field">
                <label htmlFor="src">Quelle</label>
                <select id="src" value={String(cp.source)} onChange={(e) => update(setParam(setParam(spec, 'consume', 'source', e.target.value), 'consume', 'fields', []))}>
                  <option value="">Bitte wählen</option>
                  <optgroup label="Generierte Klassen (Event)">
                    {sources.filter((s) => s.generated).map((s) => <option key={s.key} value={s.key}>{s.label}</option>)}
                  </optgroup>
                  <optgroup label={`Vorhandenes C++ (Timer)${workspace ? '' : ' – kein Workspace geladen'}`}>
                    {sources.filter((s) => !s.generated).map((s) => <option key={s.key} value={s.key}>{s.label}</option>)}
                  </optgroup>
                </select>
              </div>
              <div className="field">
                <label htmlFor="find">Quelle finden</label>
                <select id="find" value={String(cp.find)} onChange={(e) => set('consume', 'find', e.target.value)}>
                  {consume.parameter.find((p) => p.key === 'find')?.optionen?.map((o) => <option key={o.wert} value={o.wert}>{o.label}</option>)}
                </select>
              </div>
              {cp.find === 'tag' && (
                <div className="field">
                  <label htmlFor="findTag">Tag der Quelle</label>
                  <input id="findTag" list="findTag-list" value={String(cp.findTag)} onChange={(e) => set('consume', 'findTag', e.target.value)} />
                  <datalist id="findTag-list">{tags.map((t) => <option key={t} value={t} />)}</datalist>
                </div>
              )}
            </div>
            {findHint(String(cp.find), !!source?.isActor, spec.baseType === 'UserWidget') && (
              <p className="hint">{findHint(String(cp.find), !!source?.isActor, spec.baseType === 'UserWidget')}</p>
            )}
            {source && (
              <fieldset className="fields-pick">
                <legend>Gelesene Werte {source.generated ? '(aus dem Event)' : '(per Timer)'}</legend>
                {source.fields.map((f) => {
                  const picked = Array.isArray(cp.fields) && cp.fields.includes(f.name);
                  return (
                    <label key={f.name} className="check">
                      <input
                        type="checkbox"
                        checked={picked}
                        onChange={() => {
                          const cur = Array.isArray(cp.fields) ? cp.fields : [];
                          set('consume', 'fields', picked ? cur.filter((x) => x !== f.name) : [...cur, f.name]);
                        }}
                      />
                      <code>{f.name}</code> <span className="muted">{f.type}</span>
                    </label>
                  );
                })}
              </fieldset>
            )}
            {issuesOf('consume').map((i, k) => <div key={k} className={`issue ${i.severity}`}>{i.message}</div>)}
          </>
        )}
      </section>

      <section className="card">
        <h2>Entscheidung nach Werten</h2>
        {!hasDecide ? (
          <div className="empty">
            <p className="muted">{decide.beschreibung}</p>
            <button className="primary" onClick={() => turnOn('decide')}>Einschalten</button>
          </div>
        ) : (
          <>
            <div className="decide-row">
              <span>Wenn</span>
              <select aria-label="Wert" value={String(dp.value)} onChange={(e) => set('decide', 'value', e.target.value)}>
                <option value="">Wert wählen</option>
                {values.map((v) => <option key={v.key} value={v.key}>{v.label}</option>)}
              </select>
              <select aria-label="Vergleich" value={String(dp.op)} onChange={(e) => set('decide', 'op', e.target.value)}>
                {decide.parameter.find((p) => p.key === 'op')?.optionen?.map((o) => <option key={o.wert} value={o.wert}>{o.label}</option>)}
              </select>
              <input aria-label="Schwelle" type="number" step="any" value={Number(dp.threshold)} onChange={(e) => Number.isFinite(e.target.valueAsNumber) && set('decide', 'threshold', e.target.valueAsNumber)} />
              <span>ist, dann Modus</span>
              <input aria-label="Modus aktiv" value={String(dp.activeLabel)} onChange={(e) => set('decide', 'activeLabel', e.target.value)} />
              <span>, sonst</span>
              <input aria-label="Modus normal" value={String(dp.idleLabel)} onChange={(e) => set('decide', 'idleLabel', e.target.value)} />
            </div>
            <p className="muted">Andere Funktionen wie Ausrichten oder Feuern arbeiten nur im aktiven Modus. Das Enum heißt <code>E{names.short}Mode</code>.</p>
            {issuesOf('decide').map((i, k) => <div key={k} className={`issue ${i.severity}`}>{i.message}</div>)}
          </>
        )}
      </section>

      <div className="step-actions">
        <button className="ghost" onClick={() => dispatch({ type: 'step', step: 'features' })}>Zurück</button>
        <span className="spacer" />
        <button className="primary" onClick={() => dispatch({ type: 'step', step: 'placement' })}>Weiter zur Platzierung</button>
      </div>
    </div>
  );
}
