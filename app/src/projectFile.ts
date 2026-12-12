import { mergeProjects, type Project } from '@bcs/core';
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
  /** Speichert den Arbeitsstand (Standard: den aktuellen) und gibt den Pfad im Projekt zurück. */
  save: (p?: Project) => Promise<string>;
  /**
   * Speichert nach dem Schreiben ins Projekt. Klassen, die nur in der Datei im Projekt stehen (z. B. per Kommandozeile
   * erzeugt), bleiben erhalten und kommen auch in die App. Ihre Dateien liegen ja weiter im Projekt.
   */
  saveMerged: (p: Project) => Promise<{ path: string; project: Project; added: string[] }>;
  /** Wie `saveMerged`, übernimmt zusätzliche Klassen in die App und sagt Bescheid. Gibt den Pfad zurück. */
  saveAfterWrite: (p: Project) => Promise<string>;
  /** Liest den Arbeitsstand aus dem Projekt. `null`, wenn dort noch keiner liegt. */
  load: () => Promise<Project | null>;
}

export function useProjectStore(): ProjectStore {
  const { bridge, project, dispatch } = useStudio();
  const { status, hello } = bridge.connection;
  const saveMerged: ProjectStore['saveMerged'] = async (p) => {
    const file = await bridge.request('project.load', {});
    let merged = { project: p, added: [] as string[] };
    if (file.content !== null) {
      try {
        merged = mergeProjects(p, parseProject(file.content), 'keep');
      } catch {
        // unlesbare Datei: mit dem Stand der App überschreiben
      }
    }
    const { path } = await bridge.request('project.save', { content: serializeProject(merged.project) });
    return { path, ...merged };
  };
  return {
    available: status === 'connected' && !!hello?.capabilities.includes('project.store'),
    fileName: hello ? `${hello.project}.bcsproj` : '',
    save: async (p?: Project) => (await bridge.request('project.save', { content: serializeProject(p ?? project) })).path,
    saveMerged,
    saveAfterWrite: async (p: Project) => {
      const r = await saveMerged(p);
      if (r.added.length) {
        dispatch({ type: 'mergeProject', project: r.project });
        dispatch({ type: 'toast', kind: 'info', text: `${r.added.length} weitere Klassen aus der Datei im Projekt behalten: ${r.added.join(', ')}.` });
      }
      return r.path;
    },
    load: async () => {
      const file = await bridge.request('project.load', {});
      return file.content === null ? null : parseProject(file.content);
    },
  };
}

