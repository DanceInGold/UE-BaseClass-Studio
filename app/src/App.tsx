import { useCallback, useEffect, useMemo, useReducer } from 'react';
import { generateProject, type ClassSpec, type FeatureChange } from '@bcs/core';
import { buildCatalog } from './data';
import { initialState, persist, reducer, STEPS } from './state';
import { Ctx, type StudioContext } from './context';
import { Header } from './components/Header';
import { ClassList } from './components/ClassList';
import { StepClass } from './components/StepClass';
import { StepFeatures } from './components/StepFeatures';
import { StepInterfaces } from './components/StepInterfaces';
import { StepPlacement } from './components/StepPlacement';
import { ClassGraphView } from './components/ClassGraph';
import { ProjectOverview } from './components/ProjectOverview';
import { StepCode } from './components/StepCode';
import { StepWrite } from './components/StepWrite';
import { useBridge } from './bridge';
import { FileViewer } from './components/FileViewer';
import { Toasts } from './components/Toasts';
import { WorldMapView } from './components/WorldMap';
import { LivingWorldView } from './components/LivingWorld';
import { ProjectFileSync } from './components/ProjectFileSync';

export function App() {
  const [state, dispatch] = useReducer(reducer, undefined, initialState);
  const bridge = useBridge(dispatch);
  const loaded = useMemo(() => buildCatalog(state.extraPresets), [state.extraPresets]);
  const { catalog } = loaded;

  useEffect(() => persist(state.project), [state.project]);
  useEffect(() => {
    const errs = loaded.issues.filter((i) => i.severity === 'error');
    if (errs.length) dispatch({ type: 'toast', kind: 'error', text: `Presets: ${errs.length} Fehler. ${errs[0]!.message}` });
    else if (state.extraPresets.length) dispatch({ type: 'toast', kind: 'info', text: `${catalog.presets.length} Presets und ${catalog.features.length} Bausteine geladen.` });
  }, [loaded]); // eslint-disable-line react-hooks/exhaustive-deps

  const result = useMemo(() => generateProject(catalog, state.project, state.workspace ?? undefined), [catalog, state.project, state.workspace]);
  const spec = state.project.classes[state.selected];
  const labels = useMemo(() => Object.fromEntries(catalog.features.map((f) => [f.id, f.label])), [catalog]);

  const update = useCallback(
    (next: ClassSpec, changes?: FeatureChange[]) => dispatch({ type: 'updateClass', index: state.selected, spec: next, ...(changes ? { changes } : {}), labels }),
    [state.selected, labels],
  );
  const dismiss = useCallback((id: number) => dispatch({ type: 'dismiss', id }), []);

  const ctx: StudioContext = {
    catalog,
    project: state.project,
    workspace: state.workspace,
    result,
    index: state.selected,
    spec,
    classIssues: spec ? result.issues.filter((i) => i.className === spec.name) : [],
    dispatch,
    bridge,
    update,
  };

  const previewFiles = spec ? result.files.filter((f) => f.className === spec.name && f.owner === 'tool') : [];
  const graph = state.view === 'graph';
  const showPreview = state.showPreview && state.view === 'steps' && state.step !== 'code' && state.step !== 'write' && !!spec;
  const stepIndex = STEPS.findIndex((s) => s.id === state.step);

  return (
    <Ctx.Provider value={ctx}>
      <ProjectFileSync />
      <div className={`app ${showPreview ? 'with-preview' : ''}`}>
        <Header workspaceName={state.workspaceName} showPreview={state.showPreview} />
        <ClassList view={state.view} />
        <main className={`main ${state.view === 'world' || state.view === 'living' ? 'full' : ''}`}>
          {state.view === 'overview' ? (
            <ProjectOverview request={state.overviewRequest} />
          ) : state.view === 'world' ? (
            <WorldMapView />
          ) : state.view === 'living' ? (
            <LivingWorldView />
          ) : graph ? (
            <ClassGraphView />
          ) : spec ? (
            <>
              <ol className="stepper">
                {STEPS.map((s, i) => (
                  <li key={s.id}>
                    <button className={`stepper-item ${s.id === state.step ? 'active' : ''} ${i < stepIndex ? 'done' : ''}`} onClick={() => dispatch({ type: 'step', step: s.id })} title={`${s.label}: ${s.hint}`} aria-current={s.id === state.step ? 'step' : undefined}>
                      <span className="num">{i + 1}</span>
                      <span className="stepper-text">
                        <span className="stepper-label">{s.label}</span>
                        <span className="stepper-hint">{s.hint}</span>
                      </span>
                    </button>
                  </li>
                ))}
              </ol>
              {state.step === 'class' && <StepClass />}
              {state.step === 'features' && <StepFeatures />}
              {state.step === 'interfaces' && <StepInterfaces />}
              {state.step === 'placement' && <StepPlacement />}
              {state.step === 'code' && <StepCode />}
              {state.step === 'write' && <StepWrite />}
            </>
          ) : (
            <div className="empty-state">Noch keine Klasse. Links mit „Neue Klasse“ anfangen.</div>
          )}
        </main>
        {showPreview && (
          <aside className="preview" aria-label="Live-Vorschau">
            <div className="section-title">Live-Vorschau <span className="muted">generierte Base</span></div>
            <FileViewer files={previewFiles} compact />
          </aside>
        )}
        <Toasts toasts={state.toasts} onDismiss={dismiss} />
      </div>
    </Ctx.Provider>
  );
}
