import { useRef } from 'react';
import type { Workspace } from '@bcs/core';
import { useStudio } from '../context';
import { download, readJsonFiles } from '../util';
import { sampleProject, sampleWorkspace } from '../data';
import { ConnectionPill } from './Connection';
import { MenuButton } from './Menu';
import { asProject, serializeProject, useProjectStore } from '../projectFile';

export function Header({ workspaceName, showPreview }: { workspaceName: string; showPreview: boolean }) {
  const { project, dispatch, workspace } = useStudio();
  const projectInput = useRef<HTMLInputElement>(null);
  const workspaceInput = useRef<HTMLInputElement>(null);
  const presetInput = useRef<HTMLInputElement>(null);

  const store = useProjectStore();

  const fail = (e: unknown) => dispatch({ type: 'toast', kind: 'error', text: `Datei nicht lesbar: ${(e as Error).message}` });
  const saveFile = () => download(`${project.module}.bcsproj`, serializeProject(project), 'application/json');
  const openFile = () => projectInput.current?.click();
  const saveToProject = async () => {
    try {
      dispatch({ type: 'toast', kind: 'info', text: `Arbeitsstand im Projekt gespeichert: ${await store.save()}` });
    } catch (e) {
      dispatch({ type: 'toast', kind: 'error', text: `Speichern fehlgeschlagen: ${(e as Error).message}` });
    }
  };
  const openFromProject = async () => {
    try {
      const loaded = await store.load();
      if (!loaded) dispatch({ type: 'toast', kind: 'info', text: `Im Projekt liegt noch kein Arbeitsstand (${store.fileName}).` });
      else {
        dispatch({ type: 'loadProject', project: loaded });
        dispatch({ type: 'toast', kind: 'info', text: `${store.fileName} aus dem Projekt geladen: ${loaded.classes.length} Klassen.` });
      }
    } catch (e) {
      dispatch({ type: 'toast', kind: 'error', text: `${store.fileName} nicht lesbar: ${(e as Error).message}` });
    }
  };

  return (
    <header className="topbar">
      <div className="brand">
        <span className="logo" aria-hidden>◆</span>
        <span>UE BaseClass Studio</span>
        <ConnectionPill />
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
        {store.available ? (
          <>
            <MenuButton label="Öffnen" items={[
              { label: 'Aus dem Projekt', hint: store.fileName, onSelect: () => void openFromProject() },
              { label: 'Aus einer Datei …', onSelect: openFile },
            ]} />
            <MenuButton label="Speichern" items={[
              { label: 'Im Projekt', hint: store.fileName, onSelect: () => void saveToProject() },
              { label: 'Als Datei herunterladen', onSelect: saveFile },
            ]} />
          </>
        ) : (
          <>
            <button className="ghost small" onClick={openFile}>Öffnen</button>
            <button className="ghost small" onClick={saveFile}>Speichern</button>
          </>
        )}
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
          dispatch({ type: 'loadProject', project: asProject(f?.data) });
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
