import { useRef } from 'react';
import type { Project, Workspace } from '@bcs/core';
import { useStudio } from '../context';
import { download, readJsonFiles } from '../util';
import { sampleProject, sampleWorkspace } from '../data';

export function Header({ workspaceName, showPreview }: { workspaceName: string; showPreview: boolean }) {
  const { project, dispatch, workspace } = useStudio();
  const projectInput = useRef<HTMLInputElement>(null);
  const workspaceInput = useRef<HTMLInputElement>(null);
  const presetInput = useRef<HTMLInputElement>(null);

  const fail = (e: unknown) => dispatch({ type: 'toast', kind: 'error', text: `Datei nicht lesbar: ${(e as Error).message}` });

  return (
    <header className="topbar">
      <div className="brand">
        <span className="logo" aria-hidden>◆</span>
        <span>UE BaseClass Studio</span>
        <span className="badge" title="Ohne Unreal-Verbindung. Workspace-Daten kommen aus einer Datei.">Offline</span>
      </div>
      <label className="module">
        Modul
        <input value={project.module} spellCheck={false} onChange={(e) => dispatch({ type: 'setModule', module: e.target.value.trim() })} aria-label="Modulname" />
        <code className="muted">{project.module.toUpperCase()}_API</code>
      </label>
      <div className="workspace" title="Workspace-Schnappschuss: Blueprints, Tags, vorhandene C++-Klassen">
        Workspace: <strong>{workspace ? workspaceName : 'keiner'}</strong>
      </div>
      <span className="spacer" />
      <div className="menu">
        <button className="ghost small" onClick={() => projectInput.current?.click()}>Öffnen</button>
        <button className="ghost small" onClick={() => download(`${project.module}.bcsproj`, JSON.stringify(project, null, 2) + '\n', 'application/json')}>Speichern</button>
        <button className="ghost small" onClick={() => workspaceInput.current?.click()}>Workspace laden</button>
        <button className="ghost small" onClick={() => presetInput.current?.click()} title="Eigene *.preset.json und *.baustein.json hinzufügen">Presets hinzufügen</button>
        <button
          className="ghost small"
          onClick={() => {
            dispatch({ type: 'loadProject', project: sampleProject });
            dispatch({ type: 'loadWorkspace', workspace: sampleWorkspace, name: 'Beispiel: SpaceGame' });
          }}
        >
          Beispiel
        </button>
        <button className="ghost small" aria-pressed={showPreview} onClick={() => dispatch({ type: 'togglePreview' })}>{showPreview ? 'Vorschau aus' : 'Vorschau an'}</button>
      </div>
      <input ref={projectInput} type="file" accept=".bcsproj,.json" hidden onChange={async (e) => {
        try {
          const [f] = await readJsonFiles(e.target.files);
          const p = f?.data as Project;
          if (p?.format !== 'bcsproj' || !Array.isArray(p.classes)) throw new Error('keine .bcsproj-Datei');
          dispatch({ type: 'loadProject', project: p });
        } catch (err) { fail(err); }
        e.target.value = '';
      }} />
      <input ref={workspaceInput} type="file" accept=".json" hidden onChange={async (e) => {
        try {
          const [f] = await readJsonFiles(e.target.files);
          const w = f?.data as Workspace;
          if (w?.format !== 'bcs-workspace') throw new Error('kein Workspace-Schnappschuss');
          dispatch({ type: 'loadWorkspace', workspace: w, name: f!.name });
        } catch (err) { fail(err); }
        e.target.value = '';
      }} />
      <input ref={presetInput} type="file" accept=".json" multiple hidden onChange={async (e) => {
        try {
          dispatch({ type: 'addPresets', files: await readJsonFiles(e.target.files) });
        } catch (err) { fail(err); }
        e.target.value = '';
      }} />
    </header>
  );
}
