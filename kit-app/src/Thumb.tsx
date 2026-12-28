import { useEffect, useRef } from 'react';
import type { Entry } from './backend.js';
import { loadEntry, makePortrait, onTextures, REST_ANGLE, type Portrait } from './kits.js';
import type { PlacedPart } from './scene.js';

/** Kleines Bild in 3D. Unter der Maus dreht es sich. */
export function Thumb({ project, entry, parts, id }: { project: string; entry: Entry; parts: () => PlacedPart[]; /** Ändert sich, wenn `parts` etwas anderes liefert. */ id: string }) {
  const canvas = useRef<HTMLCanvasElement>(null);
  const portrait = useRef<Portrait | null>(null);
  const frame = useRef(0);

  useEffect(() => {
    let gone = false;
    let seen = false;
    const target = canvas.current!;
    const paint = () => portrait.current?.draw(target, REST_ANGLE);
    const start = async () => {
      if (seen) return;
      seen = true;
      try {
        const kit = await loadEntry(project, entry);
        if (gone) return;
        const scale = Math.min(window.devicePixelRatio || 1, 2);
        target.width = Math.round(target.clientWidth * scale);
        target.height = Math.round(target.clientHeight * scale);
        portrait.current = makePortrait(kit, parts());
        paint();
      } catch {
        target.dataset.broken = 'true';
      }
    };
    // Erst rechnen, wenn die Kachel ins Bild kommt
    const watch = new IntersectionObserver((all) => all.some((one) => one.isIntersecting) && void start(), { rootMargin: '200px' });
    watch.observe(target);
    const stop = onTextures((changed) => changed === entry.id && paint());
    return () => {
      gone = true;
      watch.disconnect();
      stop();
      cancelAnimationFrame(frame.current);
      portrait.current?.dispose();
      portrait.current = null;
    };
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [project, entry.id, entry.stamp, id]);

  const spin = () => {
    const begin = performance.now();
    const step = (now: number) => {
      portrait.current?.draw(canvas.current!, REST_ANGLE + (now - begin) / 1400);
      frame.current = requestAnimationFrame(step);
    };
    cancelAnimationFrame(frame.current);
    frame.current = requestAnimationFrame(step);
  };
  const rest = () => {
    cancelAnimationFrame(frame.current);
    portrait.current?.draw(canvas.current!, REST_ANGLE);
  };
  return <canvas ref={canvas} className="thumb" onPointerEnter={spin} onPointerLeave={rest} aria-hidden="true" />;
}
