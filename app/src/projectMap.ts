import { useCallback, useEffect, useState } from 'react';
import { StreamedMap, type ByteRange } from '@bcs/core';
import { useStudio } from './context';

/** Karte aus dem Projekt oder eine gewählte Datei. Bleibt offen, wenn man die Ansicht wechselt. */
let open: { key: string; map: StreamedMap; name: string } | null = null;

function fromBase64(text: string): Uint8Array {
  const raw = atob(text);
  const out = new Uint8Array(raw.length);
  for (let i = 0; i < raw.length; i++) out[i] = raw.charCodeAt(i);
  return out;
}

export interface FineMap {
  /** Genaue Karte. `null`: Es gibt keine, dann gilt die Grundkarte. */
  map: StreamedMap | null;
  name: string;
  /** Verzeichnis wird gerade gelesen. */
  opening: boolean;
  /** Zählt hoch, sobald neue Kacheln da sind. */
  version: number;
  /** Das verbundene Plugin ist zu alt, um die Karte des Projekts herauszugeben. */
  outdated: boolean;
  openFile: (file: File) => Promise<StreamedMap>;
}

/** Dieselbe Karte wie im Spiel: Mit Verbindung kommt sie von selbst aus dem Projekt, sonst über `openFile`. */
export function useFineMap(): FineMap {
  const { bridge, dispatch } = useStudio();
  const { status, hello } = bridge.connection;
  const connected = status === 'connected';
  const available = connected && !!hello?.capabilities.includes('world.map');
  const projectDir = hello?.projectDir ?? '';
  const [current, setCurrent] = useState(open);
  const [opening, setOpening] = useState(false);
  const [version, setVersion] = useState(0);
  const request = bridge.request;

  const use = useCallback((next: NonNullable<typeof open>) => {
    open = next;
    setCurrent(next);
  }, []);

  useEffect(() => {
    if (!current) return;
    const { map } = current;
    let frame = 0;
    // Mehrere Lieferungen in einem Bild zusammenfassen
    map.onChange = () => {
      frame ||= requestAnimationFrame(() => {
        frame = 0;
        setVersion((n) => n + 1);
      });
    };
    return () => {
      cancelAnimationFrame(frame);
      map.onChange = () => undefined;
    };
  }, [current]);

  useEffect(() => {
    if (!available) return;
    let stale = false;
    void (async () => {
      const { size, modified } = await request('world.readMap', { ranges: [] });
      const key = `${projectDir}|${size}|${modified}`;
      if (stale || !size || open?.key === key) return;
      setOpening(true);
      const read = async (ranges: ByteRange[]) => {
        const part = await request('world.readMap', { ranges });
        if (part.size !== size || part.modified !== modified) throw new Error('Die Karte im Projekt wurde ausgetauscht. Öffne die Weltkarte neu.');
        return part.data.map(fromBase64);
      };
      const map = await StreamedMap.open({ size, read });
      if (!stale) use({ key, map, name: 'Karte aus dem Projekt' });
    })()
      .catch((e: unknown) => {
        if (!stale) dispatch({ type: 'toast', kind: 'warn', text: `Karte im Projekt nicht lesbar, es gilt die grobe: ${(e as Error).message}` });
      })
      .finally(() => !stale && setOpening(false));
    return () => {
      stale = true;
      setOpening(false);
    };
  }, [available, projectDir, request, dispatch, use]);

  const openFile = async (file: File) => {
    const read = (ranges: ByteRange[]) => Promise.all(ranges.map(async ({ at, length }) => new Uint8Array(await file.slice(at, at + length).arrayBuffer())));
    const map = await StreamedMap.open({ size: file.size, read });
    use({ key: `${file.name}|${file.size}|${file.lastModified}`, map, name: file.name });
    return map;
  };

  return { map: current?.map ?? null, name: current?.name ?? '', opening, version, outdated: connected && !available, openFile };
}
