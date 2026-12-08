import { useEffect, useRef } from 'react';
import type { Project } from '@bcs/core';
import { useStudio } from './context';
import { sampleProject } from './data';

/** So steht der Arbeitsstand in der Datei: eingerückt und mit Zeilenende, damit Diffs im Repo des Nutzers klein bleiben. */
export function serializeProject(project: Project): string {
  return JSON.stringify(project, null, 2) + '\n';
}

/** Prüft, ob das Gelesene ein Arbeitsstand ist. Wirft mit einer Meldung für den Nutzer. */
export function asProject(data: unknown): Project {
  const p = data as Partial<Project> | null;
  if (!p || typeof p !== 'object' || p.format !== 'bcsproj' || !Array.isArray(p.classes)) throw new Error('keine .bcsproj-Datei');
  if (p.version !== 1) throw new Error(`Version ${String(p.version)} des Arbeitsstands kennt diese App nicht`);
  return p as Project;
}

export function parseProject(text: string): Project {
  // Eine BOM am Anfang tolerieren (docs/adr/0006).
  return asProject(JSON.parse(text.replace(/^﻿/, '')));
}

export interface ProjectStore {
  /** Das verbundene Plugin kann den Arbeitsstand neben der .uproject lesen und schreiben (FR-P11). */
  available: boolean;
  /** Name der Datei im Projektordner, z. B. `SpaceGame.bcsproj`. */
  fileName: string;
  /** Speichert den aktuellen Arbeitsstand und gibt den Pfad im Projekt zurück. */
  save: () => Promise<string>;
  /** Liest den Arbeitsstand aus dem Projekt. `null`, wenn dort noch keiner liegt. */
  load: () => Promise<Project | null>;
}

export function useProjectStore(): ProjectStore {
  const { bridge, project } = useStudio();
  const { status, hello } = bridge.connection;
  return {
    available: status === 'connected' && !!hello?.capabilities.includes('project.store'),
    fileName: hello ? `${hello.project}.bcsproj` : '',
    save: async () => (await bridge.request('project.save', { content: serializeProject(project) })).path,
    load: async () => {
      const file = await bridge.request('project.load', {});
      return file.content === null ? null : parseProject(file.content);
    },
  };
}

/**
 * Schaut nach dem Verbinden einmal nach, ob im Projekt ein Arbeitsstand liegt.
 * Zeigt die App noch das unveränderte Beispiel, wird er gleich geladen. Sonst gibt es nur einen Hinweis,
 * damit nichts überschrieben wird, woran gerade gearbeitet wird.
 */
export function ProjectFileSync(): null {
  const { project, dispatch } = useStudio();
  const store = useProjectStore();
  const current = useRef(project);
  current.current = project;
  const load = useRef(store.load);
  load.current = store.load;
  const checked = useRef(false);

  useEffect(() => {
    if (!store.available) {
      checked.current = false;
      return;
    }
    if (checked.current) return;
    checked.current = true;
    const fileName = store.fileName;
    void load.current().then(
      (saved) => {
        if (!saved || serializeProject(saved) === serializeProject(current.current)) return;
        if (serializeProject(current.current) === serializeProject(sampleProject)) {
          dispatch({ type: 'loadProject', project: saved });
          dispatch({ type: 'toast', kind: 'info', text: `${fileName} aus dem Projekt geladen: ${saved.classes.length} Klassen.` });
        } else {
          dispatch({ type: 'toast', kind: 'info', text: `Im Projekt liegt ein gespeicherter Arbeitsstand (${fileName}). Über „Öffnen“ kannst du ihn laden.` });
        }
      },
      (e: unknown) => dispatch({ type: 'toast', kind: 'warn', text: `${fileName} im Projekt ist nicht lesbar: ${(e as Error).message}` }),
    );
  }, [store.available, store.fileName, dispatch]);

  return null;
}
