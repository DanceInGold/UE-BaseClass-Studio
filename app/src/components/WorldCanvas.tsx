import { useCallback, useEffect, useLayoutEffect, useRef, useState } from 'react';
import { formatLatitude, formatLongitude, geoToUnit, isCoverZone, kindOf, StreamedMap, TILE_EXTENT, unitToGeo, type LandMap, type LandTile, type LonLat, type SeaArea, type WorldZone, type ZoneKind, type ZonePolygon, type ZoneSide } from '@bcs/core';
import { appendPoint, clampView, copiesInView, isEditable, minWorld, nauticalMiles, round, tilesInView, tileToDraw, toScreen, toUnit, unitBounds, withRing, zoomAt, type MapView, type Size, type UnitBounds } from '../worldMap';

const WATER = '#13202e';
const LAND = '#3a4238';
const COAST = '#8d9a84';
export const SIDE_COLOR: Record<ZoneSide, string> = { friendly: '#3ecf8e', neutral: '#b9c0ca', enemy: '#ff6b6b' };
const KIND_COLOR: Partial<Record<ZoneKind, string>> = { weather: '#5aa9ff', build: '#f2b84b' };
/** Gebiete und Spawnzonen in der Farbe ihrer Seite, Wetter blau, Bauen orange. */
export const zoneColor = (zone: WorldZone): string => KIND_COLOR[kindOf(zone)] ?? SIDE_COLOR[zone.side];
/** Ab hier Packeis im Spiel (Standardwert von `ws_ice`). */
const ICE_LATITUDE = 80;

interface Shape {
  bounds: UnitBounds;
  /** Ringe in Weltanteilen. */
  rings: [number, number][][];
}

const shapes = new WeakMap<ZonePolygon[], Shape>();
function shapeOf(polygons: ZonePolygon[]): Shape {
  let s = shapes.get(polygons);
  if (!s) {
    s = { bounds: unitBounds(polygons), rings: polygons.flat().map((r) => r.map(([lon, lat]) => geoToUnit(lon, lat))) };
    shapes.set(polygons, s);
  }
  return s;
}

const tilePaths = new WeakMap<LandTile, { land: Path2D; coast: Path2D }>();
function pathsOf(t: LandTile) {
  let p = tilePaths.get(t);
  if (!p) {
    p = { land: new Path2D(), coast: new Path2D() };
    for (let i = 0; i < t.triangles.length; i += 3) {
      const [a, b, c] = [t.triangles[i]! * 2, t.triangles[i + 1]! * 2, t.triangles[i + 2]! * 2];
      p.land.moveTo(t.points[a]!, t.points[a + 1]!);
      p.land.lineTo(t.points[b]!, t.points[b + 1]!);
      p.land.lineTo(t.points[c]!, t.points[c + 1]!);
      p.land.closePath();
    }
    for (let i = 0; i < t.coast.length; i += 2) {
      const [a, b] = [t.coast[i]! * 2, t.coast[i + 1]! * 2];
      p.coast.moveTo(t.points[a]!, t.points[a + 1]!);
      p.coast.lineTo(t.points[b]!, t.points[b + 1]!);
    }
    tilePaths.set(t, p);
  }
  return p;
}

const ids = new WeakMap<LandTile, number>();
let nextId = 0;
const pathId = (t: LandTile): number => {
  if (!ids.has(t)) ids.set(t, nextId++);
  return ids.get(t)!;
};

export interface WorldCanvasProps {
  /** Karte mit den genauesten Küsten, die es gibt. */
  map: LandMap;
  /** Mitgelieferte Grundkarte, bis die Kacheln der genauen da sind. */
  base: LandMap;
  /** Zählt hoch, wenn neue Kacheln geladen sind. */
  mapVersion: number;
  areas: SeaArea[];
  zones: WorldZone[];
  selected: WorldZone | null;
  /** Angeklickte Stelle. */
  picked: LonLat | null;
  /** Gebiet, das gerade hervorgehoben ist (noch keine Zone). */
  highlight: ZonePolygon[] | null;
  view: MapView | null;
  onView: (v: MapView) => void;
  onSize: (s: Size) => void;
  /** Punkte der Zone, die gerade gezeichnet wird. `null`: nicht zeichnen. */
  draft: LonLat[] | null;
  onDraft: (points: LonLat[]) => void;
  onDraftDone: () => void;
  onPick: (at: LonLat) => void;
  onEdit: (zone: WorldZone, step: boolean) => void;
}

type Drag = { kind: 'pan'; x: number; y: number; view: MapView; moved: boolean } | { kind: 'vertex'; index: number; first: boolean };

/** Die Karte selbst: Land, Zonen, Seegebiete. Ziehen verschiebt, das Mausrad vergrößert. */
export function WorldCanvas(props: WorldCanvasProps) {
  const { map, base, mapVersion, areas, zones, selected, picked, highlight, view, draft } = props;
  const box = useRef<HTMLDivElement>(null);
  const canvas = useRef<HTMLCanvasElement>(null);
  const [size, setSize] = useState<Size>({ width: 0, height: 0 });
  const [mouse, setMouse] = useState<{ x: number; y: number } | null>(null);
  const drag = useRef<Drag | null>(null);
  const pinch = useRef(new Map<number, { x: number; y: number }>());
  const { onSize, onView } = props;

  useLayoutEffect(() => {
    const el = box.current!;
    const measure = () => {
      const next = { width: el.clientWidth, height: el.clientHeight };
      setSize(next);
      onSize(next);
    };
    measure();
    const observer = new ResizeObserver(measure);
    observer.observe(el);
    return () => observer.disconnect();
  }, [onSize]);

  const latest = useRef({ view, size });
  latest.current = { view, size };

  // React hört das Mausrad passiv ab, hier muss das Scrollen der Seite aber aus sein.
  useEffect(() => {
    const el = canvas.current!;
    const onWheel = (e: WheelEvent) => {
      e.preventDefault();
      const { view: v, size: s } = latest.current;
      if (!v) return;
      const pixels = e.deltaMode === 1 ? e.deltaY * 33 : e.deltaY;
      const next = zoomAt(v, s, e.offsetX, e.offsetY, Math.exp(-Math.max(-200, Math.min(200, pixels)) / 300));
      latest.current.view = next;
      onView(next);
    };
    el.addEventListener('wheel', onWheel, { passive: false });
    return () => el.removeEventListener('wheel', onWheel);
  }, [onView]);

  const editable = selected && !draft && isEditable(selected) ? selected : null;
  const ring = editable?.polygons[0]![0]!;

  /** Bildschirmpunkt einer Länge und Breite, im Bild der Welt, das der Mitte am nächsten ist. */
  const project = useCallback((p: LonLat, near = 0.5): [number, number] => {
    if (!view) return [0, 0];
    const [u, v] = geoToUnit(...p);
    return toScreen(view, size, u + Math.round(view.u - near), v);
  }, [view, size]);
  const centerOf = (points: LonLat[]) => (points.length ? geoToUnit(points.reduce((s, p) => s + p[0], 0) / points.length, 0)[0] : 0.5);

  const vertexAt = (x: number, y: number): { index: number; insert: boolean } | null => {
    if (!ring) return null;
    const near = centerOf(ring);
    const points = ring.map((p) => project(p, near));
    const hit = points.findIndex(([px, py]) => Math.hypot(px - x, py - y) < 10);
    if (hit >= 0) return { index: hit, insert: false };
    const mid = points.findIndex(([px, py], i) => {
      const [qx, qy] = points[(i + 1) % points.length]!;
      return Math.hypot(px - qx, py - qy) > 30 && Math.hypot((px + qx) / 2 - x, (py + qy) / 2 - y) < 9;
    });
    return mid >= 0 ? { index: mid + 1, insert: true } : null;
  };

  useEffect(() => {
    const el = canvas.current;
    if (!el || !view || !size.width) return;
    const ratio = window.devicePixelRatio || 1;
    if (el.width !== Math.round(size.width * ratio) || el.height !== Math.round(size.height * ratio)) {
      el.width = Math.round(size.width * ratio);
      el.height = Math.round(size.height * ratio);
    }
    const g = el.getContext('2d')!;
    g.setTransform(ratio, 0, 0, ratio, 0, 0);
    g.fillStyle = WATER;
    g.fillRect(0, 0, size.width, size.height);

    const [u0, v0] = toUnit(view, size, 0, 0);
    const [u1, v1] = toUnit(view, size, size.width, size.height);
    const areaPath = (polygons: ZonePolygon[]): Path2D | null => {
      const s = shapeOf(polygons);
      if (s.bounds.south < v0 || s.bounds.north > v1) return null;
      const copies = copiesInView(view, size, s.bounds.west, s.bounds.east);
      if (!copies.length) return null;
      const path = new Path2D();
      for (const k of copies) {
        for (const r of s.rings) {
          r.forEach(([u, v], i) => (i ? path.lineTo(...toScreen(view, size, u + k, v)) : path.moveTo(...toScreen(view, size, u + k, v))));
          path.closePath();
        }
      }
      return path;
    };
    const paint = (polygons: ZonePolygon[], color: string, fill: number, width: number, dash: number[] = []) => {
      const path = areaPath(polygons);
      if (!path) return;
      g.fillStyle = color;
      g.globalAlpha = fill;
      g.fill(path, 'evenodd');
      g.globalAlpha = 1;
      g.strokeStyle = color;
      g.lineWidth = width;
      g.setLineDash(dash);
      g.stroke(path);
      g.setLineDash([]);
    };
    // Gestrichelt: keine Gebiete
    const dashOf = (z: WorldZone) => (kindOf(z) === 'territory' ? [] : [8, 5]);
    const paintZone = (z: WorldZone, active = false) => {
      if (active) paint(z.polygons, zoneColor(z), 0.32, 2.5, dashOf(z));
      else if (z !== selected) paint(z.polygons, zoneColor(z), kindOf(z) === 'territory' ? 0.2 : 0.12, 1.2, dashOf(z));
    };
    // Zonen über das ganze Wasser liegen unter dem Land, so enden sie genau an der Küste
    for (const z of zones) if (isCoverZone(z)) paintZone(z);
    if (selected && isCoverZone(selected)) paintZone(selected, true);

    // Land: ein Pfad für alle Kacheln, sonst blieben an den Rändern feine Linien stehen.
    const land = new Path2D();
    const coast = new Path2D();
    /** Gröbere Kacheln gelten nur dort, wo es nichts Feineres gibt: je Kachel ein Ausschnitt aus allen Feldern, die sie füllt. */
    const coarse = new Map<string, { m: DOMMatrix; tile: LandTile; clip: Path2D }>();
    if (map instanceof StreamedMap) map.forgetWanted();
    for (const t of tilesInView(view, size, map.maxStage)) {
      const edge = view.world / 2 ** t.stage;
      const [x, y] = toScreen(view, size, t.column / 2 ** t.stage, t.row / 2 ** t.stage);
      const found = tileToDraw(map, base, t.stage, t.wrapped, t.row);
      if ('land' in found) {
        if (found.land) land.rect(x, y, edge, edge);
        continue;
      }
      const up = 2 ** (t.stage - found.entry.stage);
      const scale = (edge * up) / TILE_EXTENT;
      const m = new DOMMatrix([scale, 0, 0, scale, x - (t.wrapped % up) * edge, y - (t.row % up) * edge]);
      if (up > 1) {
        const world = Math.floor(t.column / 2 ** t.stage);
        const key = `${pathId(found.tile)}/${world}`;
        const part = coarse.get(key) ?? { m, tile: found.tile, clip: new Path2D() };
        part.clip.rect(x - 0.5, y - 0.5, edge + 1, edge + 1);
        coarse.set(key, part);
        continue;
      }
      const p = pathsOf(found.tile);
      land.addPath(p.land, m);
      coast.addPath(p.coast, m);
    }
    g.fillStyle = LAND;
    g.strokeStyle = COAST;
    g.lineWidth = 1;
    for (const { m, tile, clip } of coarse.values()) {
      const p = pathsOf(tile);
      const [partLand, partCoast] = [new Path2D(), new Path2D()];
      partLand.addPath(p.land, m);
      partCoast.addPath(p.coast, m);
      g.save();
      g.clip(clip);
      g.fill(partLand);
      g.stroke(partCoast);
      g.restore();
    }
    g.fill(land);
    g.stroke(coast);

    // Gradnetz, Packeis und die Naht bei 180°
    const step = [30, 15, 10, 5, 2, 1, 0.5, 0.25, 0.1].find((s) => (s / 360) * view.world < 220) ?? 0.1;
    g.font = '11px system-ui, sans-serif';
    g.lineWidth = 1;
    for (let lon = Math.ceil(((u0 - 0.5) * 360) / step) * step; lon <= (u1 - 0.5) * 360; lon += step) {
      const x = Math.round(toScreen(view, size, lon / 360 + 0.5, 0)[0]) + 0.5;
      const seam = Math.abs(Math.abs(lon - 360 * Math.round(lon / 360)) - 180) < 1e-6;
      g.strokeStyle = seam ? 'rgba(242, 184, 75, 0.5)' : 'rgba(160, 190, 220, 0.10)';
      g.beginPath();
      g.moveTo(x, 0);
      g.lineTo(x, size.height);
      g.stroke();
    }
    for (let lat = Math.ceil(unitToGeo(0, v1).latitude / step) * step; lat <= unitToGeo(0, v0).latitude; lat += step) {
      const y = Math.round(toScreen(view, size, 0, geoToUnit(0, lat)[1])[1]) + 0.5;
      g.strokeStyle = 'rgba(160, 190, 220, 0.10)';
      g.beginPath();
      g.moveTo(0, y);
      g.lineTo(size.width, y);
      g.stroke();
    }
    g.fillStyle = 'rgba(220, 235, 245, 0.16)';
    const north = toScreen(view, size, 0, geoToUnit(0, ICE_LATITUDE)[1])[1];
    const south = toScreen(view, size, 0, geoToUnit(0, -ICE_LATITUDE)[1])[1];
    if (north > 0) g.fillRect(0, 0, size.width, north);
    if (south < size.height) g.fillRect(0, south, size.width, size.height - south);

    for (const z of zones) if (!isCoverZone(z)) paintZone(z);
    if (selected && !isCoverZone(selected)) paintZone(selected, true);
    if (highlight) paint(highlight, '#4f9cff', 0.16, 1.5, [6, 4]);

    // Namen der Seegebiete, wenn sie hineinpassen, große zuerst
    const taken: { x: number; y: number; w: number }[] = [];
    g.textAlign = 'center';
    g.textBaseline = 'middle';
    const label = (text: string, polygons: ZonePolygon[], color: string, always: boolean) => {
      const b = shapeOf(polygons).bounds;
      const w = g.measureText(text).width;
      if (!always && (b.east - b.west) * view.world < w * 1.3) return;
      if ((b.east - b.west) * view.world > size.width * 3) return;
      const at = labelPoint(polygons);
      for (const k of copiesInView(view, size, at[0], at[0])) {
        const [x, y] = toScreen(view, size, at[0] + k, at[1]);
        if (y < 0 || y > size.height || taken.some((o) => Math.abs(o.y - y) < 15 && Math.abs(o.x - x) < (o.w + w) / 2 + 8)) continue;
        taken.push({ x, y, w });
        g.lineWidth = 3;
        g.strokeStyle = 'rgba(15, 18, 22, 0.75)';
        g.strokeText(text, x, y);
        g.fillStyle = color;
        g.fillText(text, x, y);
      }
    };
    g.font = '600 12px system-ui, sans-serif';
    for (const z of zones) label(z.name, z.polygons, '#ffffff', true);
    g.font = 'italic 12px system-ui, sans-serif';
    const named = new Set(zones.map((z) => z.source));
    for (const a of areas) if (!named.has(`sea:${a.id}`)) label(a.nameDe, a.polygons, 'rgba(170, 200, 228, 0.85)', false);

    // Griffe der gewählten Zone
    const dot = (x: number, y: number, r: number, fill: string, stroke: string) => {
      g.beginPath();
      g.arc(x, y, r, 0, Math.PI * 2);
      g.fillStyle = fill;
      g.fill();
      g.strokeStyle = stroke;
      g.lineWidth = 2;
      g.stroke();
    };
    if (ring && editable) {
      const near = centerOf(ring);
      const points = ring.map((p) => project(p, near));
      points.forEach(([x, y], i) => {
        const [qx, qy] = points[(i + 1) % points.length]!;
        if (Math.hypot(x - qx, y - qy) > 30) dot((x + qx) / 2, (y + qy) / 2, 3.5, '#161a20', zoneColor(editable));
      });
      for (const [x, y] of points) dot(x, y, 5.5, '#ffffff', zoneColor(editable));
    }
    if (picked && !draft) {
      const [x, y] = project(picked, geoToUnit(...picked)[0]);
      g.strokeStyle = '#ffffff';
      g.lineWidth = 1.5;
      g.beginPath();
      g.moveTo(x - 8, y);
      g.lineTo(x + 8, y);
      g.moveTo(x, y - 8);
      g.lineTo(x, y + 8);
      g.stroke();
    }
    if (draft?.length) {
      const near = centerOf(draft);
      const points = draft.map((p) => project(p, near));
      g.strokeStyle = '#4f9cff';
      g.fillStyle = 'rgba(79, 156, 255, 0.18)';
      g.lineWidth = 2;
      g.beginPath();
      points.forEach(([x, y], i) => (i ? g.lineTo(x, y) : g.moveTo(x, y)));
      if (mouse) g.lineTo(mouse.x, mouse.y);
      if (points.length > 1) g.fill();
      g.stroke();
      points.forEach(([x, y], i) => dot(x, y, i === 0 ? 6.5 : 4.5, i === 0 && points.length > 2 ? '#4f9cff' : '#ffffff', '#4f9cff'));
    }
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [view, size, map, base, mapVersion, areas, zones, selected, picked, highlight, draft, draft ? mouse : null, project]);

  const local = (e: React.PointerEvent | React.MouseEvent) => {
    const r = canvas.current!.getBoundingClientRect();
    return { x: e.clientX - r.left, y: e.clientY - r.top };
  };
  const geoAt = (x: number, y: number): LonLat => {
    const g = unitToGeo(...toUnit(view!, size, x, y));
    return [round(g.longitude - 360 * Math.round(g.longitude / 360)), round(g.latitude)];
  };

  const onPointerDown = (e: React.PointerEvent) => {
    if (!view || e.button > 1) return;
    const p = local(e);
    pinch.current.set(e.pointerId, p);
    canvas.current!.setPointerCapture(e.pointerId);
    const hit = editable && e.button === 0 ? vertexAt(p.x, p.y) : null;
    if (hit) {
      const index = hit.index;
      if (hit.insert) {
        const a = ring![index - 1]!;
        const b = ring![index % ring!.length]!;
        props.onEdit(withRing(editable!, [...ring!.slice(0, index), [round((a[0] + b[0]) / 2), round((a[1] + b[1]) / 2)], ...ring!.slice(index)]), true);
      }
      drag.current = { kind: 'vertex', index, first: !hit.insert };
      return;
    }
    drag.current = { kind: 'pan', ...p, view, moved: false };
  };

  const onPointerMove = (e: React.PointerEvent) => {
    const p = local(e);
    setMouse(p);
    if (!view) return;
    if (pinch.current.size === 2 && pinch.current.has(e.pointerId)) {
      // Zwei Finger: um die Mitte vergrößern
      const other = [...pinch.current].find(([id]) => id !== e.pointerId)![1];
      const before = pinch.current.get(e.pointerId)!;
      const factor = Math.hypot(p.x - other.x, p.y - other.y) / Math.max(1, Math.hypot(before.x - other.x, before.y - other.y));
      pinch.current.set(e.pointerId, p);
      if (drag.current?.kind === 'pan') drag.current.moved = true;
      props.onView(zoomAt(view, size, (p.x + other.x) / 2, (p.y + other.y) / 2, factor));
      return;
    }
    const d = drag.current;
    if (d?.kind === 'pan') {
      if (Math.hypot(p.x - d.x, p.y - d.y) > 4) d.moved = true;
      if (d.moved) props.onView(clampView({ ...d.view, u: d.view.u - (p.x - d.x) / d.view.world, v: d.view.v - (p.y - d.y) / d.view.world }, size));
    } else if (d?.kind === 'vertex' && editable) {
      const [u, v] = toUnit(view, size, p.x, p.y);
      const old = ring![d.index]!;
      const moved = appendPoint([old], u, v)[1]!;
      props.onEdit(withRing(editable, ring!.map((q, i) => (i === d.index ? moved : q))), d.first);
      d.first = false;
    }
  };

  const onPointerUp = (e: React.PointerEvent) => {
    pinch.current.delete(e.pointerId);
    const d = drag.current;
    drag.current = null;
    if (!view || d?.kind !== 'pan' || d.moved || e.button !== 0) return;
    const p = local(e);
    if (draft) {
      if (draft.length > 2) {
        const [x, y] = project(draft[0]!, centerOf(draft));
        if (Math.hypot(x - p.x, y - p.y) < 12) return props.onDraftDone();
      }
      const last = draft.length ? project(draft.at(-1)!, centerOf(draft)) : null;
      // Der zweite Klick eines Doppelklicks setzt keinen eigenen Punkt
      if (last && Math.hypot(last[0] - p.x, last[1] - p.y) < 4) return;
      props.onDraft(appendPoint(draft, ...toUnit(view, size, p.x, p.y)));
    } else props.onPick(geoAt(p.x, p.y));
  };

  const onDoubleClick = (e: React.MouseEvent) => {
    if (draft) {
      if (draft.length > 2) props.onDraftDone();
      return;
    }
    const p = local(e);
    const hit = vertexAt(p.x, p.y);
    if (hit && !hit.insert && ring!.length > 3) props.onEdit(withRing(editable!, ring!.filter((_, i) => i !== hit.index)), true);
  };

  const onKeyDown = (e: React.KeyboardEvent) => {
    if (!view) return;
    const move = 60 / view.world;
    const pan: Record<string, [number, number]> = { ArrowLeft: [-move, 0], ArrowRight: [move, 0], ArrowUp: [0, -move], ArrowDown: [0, move] };
    if (pan[e.key]) props.onView(clampView({ ...view, u: view.u + pan[e.key]![0], v: view.v + pan[e.key]![1] }, size));
    else if (e.key === '+' || e.key === '=') zoom(1.5);
    else if (e.key === '-') zoom(1 / 1.5);
    else return;
    e.preventDefault();
  };
  const zoom = (factor: number) => view && props.onView(zoomAt(view, size, size.width / 2, size.height / 2, factor));

  const at = view && mouse ? geoAt(mouse.x, mouse.y) : null;
  const leg = at && draft?.length ? nauticalMiles(draft.at(-1)!, [at[0] - 360 * Math.round((at[0] - draft.at(-1)![0]) / 360), at[1]]) : null;
  const overHandle = !!mouse && !!vertexAt(mouse.x, mouse.y);

  return (
    <div className="world-canvas" ref={box}>
      <canvas
        ref={canvas}
        tabIndex={0}
        role="application"
        aria-label="Weltkarte. Pfeiltasten verschieben, Plus und Minus vergrößern."
        style={{ cursor: draft ? 'crosshair' : overHandle ? 'move' : 'grab' }}
        onPointerDown={onPointerDown}
        onPointerMove={onPointerMove}
        onPointerUp={onPointerUp}
        onPointerCancel={(e) => { pinch.current.delete(e.pointerId); drag.current = null; }}
        onPointerLeave={() => setMouse(null)}
        onDoubleClick={onDoubleClick}
        onKeyDown={onKeyDown}
      />
      <div className="world-zoom">
        <button onClick={() => zoom(2)} aria-label="Vergrößern">+</button>
        <button onClick={() => zoom(0.5)} aria-label="Verkleinern" disabled={!view || view.world <= minWorld(size) * 1.001}>−</button>
      </div>
      <div className="world-status">
        {at ? `${formatLatitude(at[1])}  ${formatLongitude(at[0])}` : 'Ziehen verschiebt, Mausrad vergrößert'}
        {leg !== null && <strong>  {leg.toLocaleString('de-DE', { maximumFractionDigits: leg < 10 ? 1 : 0 })} sm zum letzten Punkt</strong>}
      </div>
    </div>
  );
}

const labelPoints = new WeakMap<ZonePolygon[], [number, number]>();
/** Stelle für den Namen: Mitte des breitesten Streifens auf halber Höhe der größten Fläche, liegt damit immer innen. */
function labelPoint(polygons: ZonePolygon[]): [number, number] {
  let at = labelPoints.get(polygons);
  if (at) return at;
  let best: ZonePolygon[] = [polygons[0]!];
  let bestSize = -1;
  for (const p of polygons) {
    const b = unitBounds([p]);
    const area = (b.east - b.west) * (b.south - b.north);
    if (area > bestSize) [best, bestSize] = [[p], area];
  }
  const { bounds, rings } = shapeOf(best);
  const v = (bounds.north + bounds.south) / 2;
  const cuts: number[] = [];
  for (const r of rings) {
    r.forEach(([bx, by], i) => {
      const [ax, ay] = r[(i + r.length - 1) % r.length]!;
      if (ay > v !== by > v) cuts.push(ax + ((v - ay) / (by - ay)) * (bx - ax));
    });
  }
  cuts.sort((a, b) => a - b);
  at = [(bounds.west + bounds.east) / 2, v];
  let widest = 0;
  for (let i = 0; i + 1 < cuts.length; i += 2) {
    if (cuts[i + 1]! - cuts[i]! > widest) {
      widest = cuts[i + 1]! - cuts[i]!;
      at = [(cuts[i]! + cuts[i + 1]!) / 2, v];
    }
  }
  labelPoints.set(polygons, at);
  return at;
}
