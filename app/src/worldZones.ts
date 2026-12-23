import { useCallback, useEffect, useRef, useState } from 'react';
import { emptyZones, parseZones, serializeZones, type WorldZone } from '@bcs/core';
import { useStudio } from './context';

const STORAGE_KEY = 'bcs.zones.v1';

function remembered(): WorldZone[] {
  try {
    const saved = localStorage.getItem(STORAGE_KEY);
    return saved ? parseZones(saved).zones : [];
  } catch {
    // kaputter Speicherstand: leer anfangen
    return [];
  }
}

export const zonesText = (zones: WorldZone[]): string => serializeZones({ ...emptyZones(), zones });

/** Letzte Stände, die in dieser Sitzung mit einem Projekt abgeglichen wurden. Bleibt beim Wechsel der Ansicht erhalten. */
const known = new Map<string, string | null>();

export interface ZoneStore {
  zones: WorldZone[];
  /** Ersetzt alle Zonen. `step: false` fasst mit der letzten Änderung zusammen, z. B. beim Ziehen eines Punkts. */
  change: (zones: WorldZone[], step?: boolean) => void;
  undo: (() => void) | null;
  /** Das verbundene Plugin kann Zonen lesen und schreiben. */
  available: boolean;
  /** Alles im Projekt gespeichert. */
  saved: boolean;
  /** Pfad der Datei im Projekt. */
  path: string;
  /** Kein Kartenpaket im Projekt: Das Spiel hat dann keine Küsten. */
  mapMissing: boolean;
  /** Im Projekt liegt ein anderer Stand, den die App noch nicht kennt. */
  conflict: WorldZone[] | null;
  takeProject: () => void;
  save: (force?: boolean) => Promise<void>;
}

/** Zonen der Weltkarte: im Browser gemerkt, mit Verbindung im Projekt gespeichert. */
export function useZones(): ZoneStore {
  const { bridge, dispatch } = useStudio();
  const { status, hello } = bridge.connection;
  const available = status === 'connected' && !!hello?.capabilities.includes('world.zones');
  const projectDir = hello?.projectDir ?? '';
  const [zones, setZones] = useState<WorldZone[]>(remembered);
  const [history, setHistory] = useState<WorldZone[][]>([]);
  const [file, setFile] = useState<{ path: string; content: string | null; map: boolean } | null>(null);
  const [conflict, setConflict] = useState<WorldZone[] | null>(null);
  const current = useRef(zones);
  current.current = zones;

  const store = useCallback((next: WorldZone[]) => {
    current.current = next;
    setZones(next);
    try {
      localStorage.setItem(STORAGE_KEY, zonesText(next));
    } catch {
      // Speicher voll oder gesperrt: still weiter
    }
  }, []);

  const change = useCallback((next: WorldZone[], step = true) => {
    if (step) {
      const before = current.current;
      setHistory((h) => [...h, before].slice(-50));
    }
    store(next);
  }, [store]);

  const request = bridge.request;
  useEffect(() => {
    if (!available) {
      setFile(null);
      setConflict(null);
      return;
    }
    let stale = false;
    void request('world.loadZones', {}).then((r) => {
      if (stale) return;
      setFile(r);
      if (r.content === null) return;
      const theirs = parseZones(r.content).zones;
      const text = zonesText(theirs);
      const mine = zonesText(current.current);
      if (text === mine) known.set(projectDir, text);
      else if (!current.current.length || known.get(projectDir) === mine) {
        // Hier ist nichts Eigenes: den Stand aus dem Projekt übernehmen.
        known.set(projectDir, text);
        store(theirs);
      } else if (known.get(projectDir) !== text) setConflict(theirs);
    }).catch((e: unknown) => {
      if (!stale) dispatch({ type: 'toast', kind: 'warn', text: `Zonen im Projekt nicht lesbar: ${(e as Error).message}` });
    });
    return () => {
      stale = true;
    };
  }, [available, projectDir, request, dispatch, store]);

  const save = async (force = false) => {
    try {
      const text = zonesText(current.current);
      if (!force) {
        // Zwischendurch von anderswo geändert? Dann erst fragen.
        const now = await request('world.loadZones', {});
        setFile(now);
        const theirs = now.content === null ? null : zonesText(parseZones(now.content).zones);
        if (theirs !== null && theirs !== text && theirs !== known.get(projectDir)) {
          setConflict(parseZones(now.content!).zones);
          return;
        }
      }
      const { path } = await request('world.saveZones', { content: text });
      known.set(projectDir, text);
      setConflict(null);
      setFile((f) => ({ path, content: text, map: f?.map ?? false }));
      dispatch({ type: 'toast', kind: 'info', text: `Zonen im Projekt gespeichert: ${path}` });
    } catch (e) {
      dispatch({ type: 'toast', kind: 'error', text: `Zonen nicht gespeichert: ${(e as Error).message}` });
    }
  };

  return {
    zones,
    change,
    undo: history.length
      ? () => {
          store(history.at(-1)!);
          setHistory((h) => h.slice(0, -1));
        }
      : null,
    available,
    saved: available && !!file && (file.content === null ? zones.length === 0 : known.get(projectDir) === zonesText(zones)),
    path: file?.path ?? '',
    mapMissing: !!file && !file.map,
    conflict,
    takeProject: () => {
      if (!conflict) return;
      known.set(projectDir, zonesText(conflict));
      change(conflict);
      setConflict(null);
    },
    save,
  };
}
