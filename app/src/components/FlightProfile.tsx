import { Fragment, useRef, useState, type PointerEvent as ReactPointerEvent } from 'react';
import {
  buildFlightPath,
  insertStage,
  parseFlightProfile,
  removeStage,
  serializeFlightProfile,
  speedAt,
  stageName,
  swapStages,
  type FlightProfileData,
  type FlightStage,
  type ParamValue,
  type SpeedPoint,
  type StageSteer,
} from '@bcs/core';

/**
 * Graph für das Flugprofil des Flugzeugs (Baustein ac_core, editor "flugprofil").
 * Unten die Etappen als Balken mit Pins für die Länge, darüber die Höhe am Ende jeder Etappe und eigene Tempo-Punkte,
 * die frei auf der Strecke sitzen. Die Linien zeigen die glatten Kurven, denen das Flugzeug folgt. Der Wert ist der
 * Parameter „stages“ (JSON), im erzeugten Code die Standardwerte von FlightStages und FlightSpeeds.
 */

/** Parameter, die der Graph einstellt. Die übrigen Parameter des Bausteins zeigt die App als Felder. */
export const FLIGHT_PROFILE_KEYS = ['stages'] as const;

const STEER_LABEL: Record<StageSteer, string> = { Straight: 'Geradeaus', Destination: 'Zum Ziel', Runway: 'Bahnachse' };
const STEER_HINT: Record<StageSteer, string> = {
  Straight: 'behält den Kurs vom Beginn der Etappe',
  Destination: 'dreht Richtung Ziel bzw. Beginn der Bahnachse',
  Runway: 'vor dem Reiseflug entlang der Startbahn, danach auf der verlängerten Achse der Zielbahn',
};
const STEER_COLOR: Record<StageSteer, string> = { Straight: '#4f9cff', Destination: '#2f6fd6', Runway: '#e8954a' };

// Maße der Zeichnung in viewBox-Pixeln
const W = 780;
const LEFT = 64;
const RIGHT = W - 20;
const ALT_TOP = 18;
const ALT_H = 160;
const SPD_TOP = ALT_TOP + ALT_H + 26;
const SPD_H = 110;
const BAR_TOP = SPD_TOP + SPD_H + 22;
const BAR_H = 26;
const H = BAR_TOP + BAR_H + 50;
const MIN_CRUISE_PX = 36;

const fmtLen = (cm: number) => (cm >= 100000 ? `${(cm / 100000).toLocaleString('de-DE', { maximumFractionDigits: 1 })} km` : `${Math.round(cm / 100)} m`);
const fmtAlt = (cm: number) => `${Math.round(cm / 100).toLocaleString('de-DE')} m`;
const fmtSpd = (cms: number) => `${(cms / 100).toLocaleString('de-DE', { maximumFractionDigits: 1 })} m/s`;
const fmtAngle = (rise: number, run: number) =>
  run <= 1 ? (Math.abs(rise) > 0 ? 'Sprung' : '0°') : `${((Math.atan2(rise, run) * 180) / Math.PI).toLocaleString('de-DE', { maximumFractionDigits: 1 })}°`;

interface Scales {
  /** Pixel pro cm entlang der Strecke. */
  sx: number;
  altMax: number;
  spdMax: number;
}

type DragField = 'length' | 'endHeight';

type Drag =
  | {
      kind: 'stage';
      index: number;
      field: DragField;
      /** +1: größer nach rechts bzw. oben, -1: nach links. */
      sign: number;
      startClient: number;
      startValue: number;
      /** cm pro viewBox-Pixel. */
      perPx: number;
      max: number;
      frozen: Scales;
    }
  | { kind: 'speed'; index: number; frozen: Scales }
  | { kind: 'curve'; index: number; frozen: Scales };

function scalesFor(p: FlightProfileData): Scales {
  const total = p.stages.reduce((sum, st) => sum + (st.flexible ? 0 : st.length), 0);
  return {
    sx: (RIGHT - LEFT) / (Math.max(total, 1) * 1.35),
    altMax: Math.max(...p.stages.map((st) => st.endHeight), 100) * 1.25,
    spdMax: Math.max(...p.speeds.map((pt) => pt.speed), 10) * 1.25,
  };
}

/** x-Kanten der Balken: Etappen vor dem Reiseflug hängen links, danach rechts, der Reiseflug füllt die Mitte. */
function edges(stages: FlightStage[], s: Scales): number[] {
  const flex = stages.findIndex((st) => st.flexible);
  const xs = new Array<number>(stages.length + 1).fill(0);
  xs[0] = LEFT;
  for (let i = 0; i < flex; i++) xs[i + 1] = xs[i]! + stages[i]!.length * s.sx;
  xs[stages.length] = RIGHT;
  for (let i = stages.length - 1; i > flex; i--) xs[i] = xs[i + 1]! - stages[i]!.length * s.sx;
  return xs;
}

function newStageName(stages: FlightStage[]): string {
  for (let n = 1; ; n++) {
    const name = `Custom${n}`;
    if (!stages.some((st) => st.name === name)) return name;
  }
}

/** Etappe und Stelle (0..1) zu einem x im Graphen. */
function locate(xs: number[], x: number): { stage: number; at: number } {
  const last = xs.length - 2;
  for (let i = 0; i <= last; i++) {
    if (x <= xs[i + 1]! || i === last) {
      const w = xs[i + 1]! - xs[i]!;
      return { stage: i, at: w > 0 ? Math.min(Math.max((x - xs[i]!) / w, 0), 1) : 1 };
    }
  }
  return { stage: 0, at: 0 };
}

export function FlightProfile({ values, onChange }: {
  values: Record<string, ParamValue>;
  onChange: (key: string, value: ParamValue) => void;
}) {
  const svgRef = useRef<SVGSVGElement>(null);
  const [drag, setDrag] = useState<Drag | null>(null);
  const [selected, setSelected] = useState<number | null>(null);
  const [selectedPoint, setSelectedPoint] = useState<number | null>(null);
  const profile = parseFlightProfile(values.stages);
  const { stages, speeds } = profile;
  const flex = stages.findIndex((st) => st.flexible);
  const s = drag?.frozen ?? scalesFor(profile);
  const xs = edges(stages, s);
  const yAlt = (cm: number) => ALT_TOP + ALT_H * (1 - cm / s.altMax);
  const ySpd = (cms: number) => SPD_TOP + SPD_H * (1 - cms / s.spdMax);
  const pointX = (pt: SpeedPoint) => xs[pt.stage]! + (xs[pt.stage + 1]! - xs[pt.stage]!) * pt.at;

  const commit = (next: FlightProfileData) => onChange('stages', serializeFlightProfile(next));
  const patch = (index: number, change: Partial<FlightStage>) => commit({ ...profile, stages: stages.map((st, i) => (i === index ? { ...st, ...change } : st)) });
  const patchPoint = (index: number, change: Partial<SpeedPoint>) => commit({ ...profile, speeds: speeds.map((pt, i) => (i === index ? { ...pt, ...change } : pt)) });
  const insertAt = (at: number) => {
    const before = stages[at - 1];
    const after = stages[at];
    // Höhe wie das Ende der vorigen Etappe, Lenkung passend zur Stelle
    const st: FlightStage = {
      name: newStageName(stages),
      ground: false,
      flexible: false,
      steer: at <= flex ? 'Straight' : before?.steer === 'Runway' && !before.flexible ? 'Runway' : 'Destination',
      length: 50000,
      endHeight: before && !before.ground ? before.endHeight : (after?.endHeight ?? 0),
      smooth: 1,
      curve: false,
      curveAt: 0.5,
      curveHeight: 0,
    };
    commit(insertStage(profile, at, st));
    setSelected(at);
  };
  const remove = (index: number) => {
    if (stages[index]?.flexible) return;
    commit(removeStage(profile, index));
    setSelected(null);
  };
  const move = (index: number, dir: -1 | 1) => {
    const to = index + dir;
    if (to < 0 || to >= stages.length) return;
    commit(swapStages(profile, index, to));
    setSelected(to);
  };
  const addPoint = (stage: number, at: number, speed: number) => {
    const pt = { stage, at: Math.round(at * 1000) / 1000, speed: Math.round(speed / 10) * 10 };
    commit({ ...profile, speeds: [...speeds, pt] });
    // Nach dem Sortieren: Index des neuen Punkts
    const sorted = [...speeds, pt].sort((a, b) => a.stage - b.stage || a.at - b.at);
    setSelectedPoint(sorted.indexOf(pt));
  };
  const removePoint = (index: number) => {
    commit({ ...profile, speeds: speeds.filter((_, i) => i !== index) });
    setSelectedPoint(null);
  };

  /** viewBox-Koordinaten eines Zeigers. */
  const toView = (e: { clientX: number; clientY: number }) => {
    const rect = svgRef.current?.getBoundingClientRect();
    if (!rect || rect.width <= 0) return { x: 0, y: 0 };
    const k = W / rect.width;
    return { x: (e.clientX - rect.left) * k, y: (e.clientY - rect.top) * k };
  };
  const viewPerScreen = () => {
    const rect = svgRef.current?.getBoundingClientRect();
    return rect && rect.width > 0 ? W / rect.width : 1;
  };

  const startStage = (e: ReactPointerEvent<SVGElement>, index: number, field: DragField, sign: number) => {
    e.preventDefault();
    e.stopPropagation();
    e.currentTarget.setPointerCapture(e.pointerId);
    const frozen = scalesFor(profile);
    const perPx = field === 'length' ? 1 / frozen.sx : frozen.altMax / ALT_H;
    // Längen nur so weit, dass der Reiseflug sichtbar bleibt
    const room = (xs[flex + 1]! - xs[flex]! - MIN_CRUISE_PX) / frozen.sx;
    const max = field === 'length' ? stages[index]!.length + Math.max(room, 0) : Number.POSITIVE_INFINITY;
    setSelected(index);
    setDrag({ kind: 'stage', index, field, sign, startClient: field === 'length' ? e.clientX : e.clientY, startValue: stages[index]![field], perPx, max, frozen });
  };

  const startPoint = (e: ReactPointerEvent<SVGElement>, index: number) => {
    e.preventDefault();
    e.stopPropagation();
    e.currentTarget.setPointerCapture(e.pointerId);
    setSelectedPoint(index);
    setDrag({ kind: 'speed', index, frozen: scalesFor(profile) });
  };

  /** Kurven-Pin an der Stelle x (viewBox) und Höhe y setzen, Etappe nach x. */
  const curvePinAt = (index: number, x: number, y: number, frozen: Scales): Partial<FlightStage> => {
    const a = xs[index]!;
    const b = xs[index + 1]!;
    const at = b - a > 0 ? Math.min(Math.max((x - a) / (b - a), 0), 1) : 0.5;
    const height = Math.max(Math.round((((ALT_TOP + ALT_H - y) / ALT_H) * frozen.altMax) / 100) * 100, 0);
    return { curve: true, curveAt: Math.round(at * 1000) / 1000, curveHeight: height };
  };
  const startCurve = (e: ReactPointerEvent<SVGElement>, index: number) => {
    e.preventDefault();
    e.stopPropagation();
    e.currentTarget.setPointerCapture(e.pointerId);
    setSelected(index);
    setDrag({ kind: 'curve', index, frozen: scalesFor(profile) });
  };
  /** Doppelklick in die Höhe: Kurven-Pin für die Etappe an dieser Stelle. */
  const addCurveAt = (e: { clientX: number; clientY: number }) => {
    const v = toView(e);
    if (v.y > ALT_TOP + ALT_H) return;
    const { stage } = locate(xs, v.x);
    const st = stages[stage];
    if (!st || st.ground) return;
    setSelected(stage);
    patch(stage, curvePinAt(stage, v.x, v.y, s));
  };

  const onMove = (e: ReactPointerEvent<SVGElement>) => {
    if (!drag) return;
    if (drag.kind === 'curve') {
      const v = toView(e);
      const change = curvePinAt(drag.index, v.x, v.y, drag.frozen);
      const st = stages[drag.index];
      if (st && (st.curveAt !== change.curveAt || st.curveHeight !== change.curveHeight)) patch(drag.index, change);
      return;
    }
    if (drag.kind === 'speed') {
      // frei in beide Richtungen: x wählt Etappe und Stelle, y das Tempo
      const v = toView(e);
      const { stage, at } = locate(xs, Math.min(Math.max(v.x, LEFT), RIGHT));
      const speed = Math.max(Math.round((((SPD_TOP + SPD_H - v.y) / SPD_H) * drag.frozen.spdMax) / 10) * 10, 0);
      const pt = speeds[drag.index];
      if (!pt) return;
      const next = { stage, at: Math.round(at * 1000) / 1000, speed };
      if (next.stage === pt.stage && next.at === pt.at && next.speed === pt.speed) return;
      const list = speeds.map((p, i) => (i === drag.index ? next : p));
      const sorted = [...list].sort((a, b) => a.stage - b.stage || a.at - b.at);
      // der gezogene Punkt behält seinen Index nach dem Sortieren
      const newIndex = sorted.indexOf(list[drag.index]!);
      commit({ ...profile, speeds: sorted });
      if (newIndex !== drag.index) {
        setDrag({ ...drag, index: newIndex });
        setSelectedPoint(newIndex);
      }
      return;
    }
    const client = drag.field === 'length' ? e.clientX : e.clientY;
    // Bildschirm-y wächst nach unten, Werte nach oben
    const deltaPx = (client - drag.startClient) * viewPerScreen() * (drag.field === 'length' ? 1 : -1) * drag.sign;
    const next = Math.min(Math.max(drag.startValue + deltaPx * drag.perPx, 0), drag.max);
    const rounded = Math.round(next / 100) * 100;
    if (rounded !== stages[drag.index]![drag.field]) patch(drag.index, { [drag.field]: rounded });
  };

  const end = () => setDrag(null);

  const stageHandle = (index: number, field: DragField, cx: number, cy: number, sign: number, title: string, shape: 'dot' | 'pin') => (
    <g
      key={`${field}-${index}`}
      className={`profile-handle ${drag?.kind === 'stage' && drag.index === index && drag.field === field ? 'active' : ''} ${field === 'length' ? 'h' : 'v'}`}
      onPointerDown={(e) => startStage(e, index, field, sign)}
      onPointerMove={onMove}
      onPointerUp={end}
      onPointerCancel={end}
    >
      <title>{title}</title>
      {shape === 'dot' ? <circle cx={cx} cy={cy} r={6} /> : <rect x={cx - 4} y={cy - 4} width={8} height={BAR_H + 8} rx={3} />}
      {/* größere, unsichtbare Fläche zum Greifen */}
      <circle cx={cx} cy={shape === 'dot' ? cy : cy + BAR_H / 2} r={12} className="grip" />
    </g>
  );

  // Höhe: Flugbahn wie im Code, gerade Linien zwischen den Punkten (senkrecht bei Länge 0), Biegungen nach der Glättung.
  // Gerechnet in cm (x über Grund aus der Anzeige), dann auf den Graphen abgebildet
  const pathX = xs.map((x) => (x - LEFT) / s.sx);
  const pathZ = [0, ...stages.map((st) => (st.ground ? 0 : st.endHeight))];
  const pathSmooth = [0, ...stages.map((st) => st.smooth)];
  const pinX = (i: number) => xs[i]! + (xs[i + 1]! - xs[i]!) * stages[i]!.curveAt;
  const pathPins = [null, ...stages.map((st, i) => (st.curve && !st.ground ? { x: (pinX(i) - LEFT) / s.sx, z: st.curveHeight } : null))];
  const flightPath = buildFlightPath(pathX, pathZ, pathSmooth, pathPins);
  // Tempo: wie im Code durch die Quadrate der Tempo-Punkte
  const starts = xs.slice(0, stages.length);
  const widths = stages.map((_, i) => xs[i + 1]! - xs[i]!);
  const curve = (f: (x: number) => number, y: (n: number) => number) => {
    const parts: string[] = [];
    for (let x = LEFT; x <= RIGHT + 0.01; x += 3) parts.push(`${parts.length ? 'L' : 'M'}${x.toFixed(1)},${y(f(x)).toFixed(1)}`);
    return parts.join(' ');
  };
  const altPath = flightPath.pieces.length
    ? [`M${(LEFT + flightPath.pieces[0]!.x0 * s.sx).toFixed(1)},${yAlt(flightPath.pieces[0]!.z0).toFixed(1)}`, ...flightPath.pieces.map((p) => `L${(LEFT + p.x1 * s.sx).toFixed(1)},${yAlt(p.z1).toFixed(1)}`)].join(' ')
    : '';
  const spdPath = speeds.length ? curve((x) => speedAt(profile, starts, widths, x), ySpd) : '';
  const narrow = stages.map((st, i) => xs[i + 1]! - xs[i]! < st.name.length * 6.2);
  // Höhenbeschriftungen, die zu nah an der vorigen stehen, entfallen (der Punkt bleibt)
  const heightX = (i: number) => (stages[i]!.flexible ? (xs[i]! + xs[i + 1]!) / 2 : xs[i + 1]!);
  let lastAltLabel = -Infinity;
  const altLabel = stages.map((st, i) => {
    if (st.ground) return false;
    const ok = heightX(i) - lastAltLabel >= 38;
    if (ok) lastAltLabel = heightX(i);
    return ok;
  });
  let lastSpdLabel = -Infinity;
  const spdLabel = speeds.map((pt) => {
    const ok = pointX(pt) - lastSpdLabel >= 38;
    if (ok) lastSpdLabel = pointX(pt);
    return ok;
  });
  /** Höhe, mit der eine Etappe beginnt: Ende der vorigen. */
  const startHeight = (i: number) => (i > 0 && !stages[i - 1]!.ground ? stages[i - 1]!.endHeight : 0);

  return (
    <div className="profile">
      <div className="profile-head">
        <strong>Flugprofil</strong>
        <span className="muted">
          Pins an den Balken = Länge, obere Punkte = Höhe am Ende der Etappe, rote Raute = Kurven-Pin (Doppelklick in die Höhe setzt einen, ziehen formt den Bogen, Doppelklick entfernt ihn), grüne Punkte = Tempo an dieser Stelle (frei ziehbar, Klick ins Tempo-Feld setzt einen neuen, Doppelklick löscht). + fügt eine Etappe ein.
        </span>
      </div>
      <svg ref={svgRef} viewBox={`0 0 ${W} ${H}`} className="profile-graph" role="img" aria-label="Flugprofil: Höhe, Geschwindigkeit und Etappen">
        {stages.map((st, i) => (
          <rect key={`band-${i}`} x={xs[i]} y={ALT_TOP} width={Math.max(xs[i + 1]! - xs[i]!, 0)} height={BAR_TOP - ALT_TOP - 8} className={`profile-band ${i % 2 ? 'odd' : ''} ${selected === i ? 'selected' : ''}`} onDoubleClick={addCurveAt}>
            <title>Doppelklick in die Höhe: Kurven-Pin für diese Etappe</title>
          </rect>
        ))}

        {/* Höhe */}
        <text x={8} y={ALT_TOP + 10} className="profile-axis">Höhe</text>
        <line x1={LEFT} x2={RIGHT} y1={yAlt(0)} y2={yAlt(0)} className="profile-ground" />
        <path d={altPath} className="profile-line alt" />
        {/* Kurven-Pins: Anfasser wie im Pfad-Editor, gestrichelt zu beiden Punkten der Etappe */}
        {stages.map((st, i) => {
          if (!st.curve || st.ground) return null;
          const x = pinX(i);
          const y = yAlt(st.curveHeight);
          return (
            <g
              key={`curve-${i}`}
              className={`profile-handle curve free ${(drag?.kind === 'curve' && drag.index === i) || selected === i ? 'active' : ''}`}
              onPointerDown={(e) => startCurve(e, i)}
              onPointerMove={onMove}
              onPointerUp={end}
              onPointerCancel={end}
              onDoubleClick={(e) => {
                e.stopPropagation();
                patch(i, { curve: false });
              }}
            >
              <title>{`${st.name}: Kurven-Pin (ziehen formt den Bogen, Doppelklick entfernt ihn)`}</title>
              <line x1={xs[i]} y1={yAlt(startHeight(i))} x2={x} y2={y} className="profile-curve-arm" />
              <line x1={xs[i + 1]} y1={yAlt(st.endHeight)} x2={x} y2={y} className="profile-curve-arm" />
              <rect x={x - 5} y={y - 5} width={10} height={10} transform={`rotate(45 ${x} ${y})`} />
              <circle cx={x} cy={y} r={12} className="grip" />
            </g>
          );
        })}
        {stages.map((st, i) => {
          if (st.ground) return null;
          const a = xs[i]!;
          const b = xs[i + 1]!;
          const x = heightX(i);
          return (
            <Fragment key={`alt-${i}`}>
              {!st.flexible && b - a > 40 && (
                <text x={(a + b) / 2} y={yAlt((startHeight(i) + st.endHeight) / 2) - 8} className="profile-note">{fmtAngle(st.endHeight - startHeight(i), st.length)}</text>
              )}
              {altLabel[i] && <text x={x} y={yAlt(st.endHeight) - 12} className="profile-value">{st.flexible ? `Reiseflughöhe ${fmtAlt(st.endHeight)}` : fmtAlt(st.endHeight)}</text>}
              {stageHandle(i, 'endHeight', x, yAlt(st.endHeight), 1, `${st.name}: Höhe am Ende`, 'dot')}
            </Fragment>
          );
        })}

        {/* Geschwindigkeit: Klick ins Feld setzt einen Punkt */}
        <text x={8} y={SPD_TOP + 10} className="profile-axis">Tempo</text>
        <rect
          x={LEFT}
          y={SPD_TOP}
          width={RIGHT - LEFT}
          height={SPD_H}
          className="profile-speed-area"
          onClick={(e) => {
            const v = toView(e);
            const { stage, at } = locate(xs, v.x);
            addPoint(stage, at, ((SPD_TOP + SPD_H - v.y) / SPD_H) * s.spdMax);
          }}
        >
          <title>Klick: Tempo-Punkt hier setzen</title>
        </rect>
        <line x1={LEFT} x2={RIGHT} y1={ySpd(0)} y2={ySpd(0)} className="profile-ground" />
        {spdPath && <path d={spdPath} className="profile-line spd" />}
        {speeds.map((pt, i) => {
          const x = pointX(pt);
          return (
            <Fragment key={`spd-${i}`}>
              {spdLabel[i] && <text x={x} y={ySpd(pt.speed) - 10} className="profile-value spd">{fmtSpd(pt.speed)}</text>}
              <g
                className={`profile-handle spd free ${(drag?.kind === 'speed' && drag.index === i) || selectedPoint === i ? 'active' : ''}`}
                onPointerDown={(e) => startPoint(e, i)}
                onPointerMove={onMove}
                onPointerUp={end}
                onPointerCancel={end}
                onDoubleClick={() => removePoint(i)}
              >
                <title>{`${stages[pt.stage]?.name ?? ''} bei ${Math.round(pt.at * 100)} %: ${fmtSpd(pt.speed)} (Doppelklick löscht)`}</title>
                <circle cx={x} cy={ySpd(pt.speed)} r={6} />
                <circle cx={x} cy={ySpd(pt.speed)} r={12} className="grip" />
              </g>
            </Fragment>
          );
        })}

        {/* Etappen als Balken, Farbe nach Lenkung, Boden grau */}
        {stages.map((st, i) => {
          const a = xs[i]!;
          const b = xs[i + 1]!;
          const row = i % 2 === 1 && (narrow[i] || narrow[i - 1] || narrow[i + 1]) ? 1 : 0;
          return (
            <g key={`bar-${i}`} onClick={() => setSelected(i)} className="profile-bar-group">
              <rect
                x={a + 1}
                y={BAR_TOP}
                width={Math.max(b - a - 2, 0)}
                height={BAR_H}
                rx={4}
                fill={st.flexible ? '#2a313b' : st.ground ? '#6b7a90' : STEER_COLOR[st.steer]}
                className={`profile-bar ${st.flexible ? 'cruise' : ''} ${selected === i ? 'selected' : ''}`}
              >
                <title>{`${st.name}: ${st.ground ? 'Boden' : STEER_LABEL[st.steer]}`}</title>
              </rect>
              <text x={(a + b) / 2} y={BAR_TOP + BAR_H + 15 + row * 13} className="profile-bar-label">{st.name}</text>
              {b - a > 46 && <text x={(a + b) / 2} y={BAR_TOP + BAR_H / 2 + 4} className="profile-bar-len">{st.flexible ? 'Rest' : fmtLen(st.length)}</text>}
            </g>
          );
        })}
        {stages.map((st, i) => {
          if (st.flexible) return null;
          const pre = i < flex;
          return stageHandle(i, 'length', pre ? xs[i + 1]! : xs[i]!, BAR_TOP - 4, pre ? 1 : -1, `${st.name}: Länge`, 'pin');
        })}
        {/* + zum Einfügen an jeder Kante */}
        {xs.map((x, at) => (
          <g key={`add-${at}`} className="profile-add" onClick={() => insertAt(at)}>
            <title>Etappe hier einfügen</title>
            <circle cx={x} cy={BAR_TOP + BAR_H + 40} r={7} />
            <text x={x} y={BAR_TOP + BAR_H + 44}>+</text>
          </g>
        ))}
      </svg>

      <div className="profile-legend muted">
        <span><i style={{ background: STEER_COLOR.Straight }} /> Geradeaus</span>
        <span><i style={{ background: STEER_COLOR.Destination }} /> Zum Ziel</span>
        <span><i style={{ background: STEER_COLOR.Runway }} /> Bahnachse</span>
        <span><i style={{ background: '#6b7a90' }} /> Boden</span>
      </div>

      <table className="profile-table">
        <thead>
          <tr><th>Etappe</th><th>Lenkung</th><th>Boden</th><th>Länge (m)</th><th>Höhe am Ende (m)</th><th title="Länge der Anfasser am Ende der Etappe: 100 % ganzer Bogen, 0 % scharfer Knick im Punkt. Übergänge sind sonst immer ohne Knick">Glättung (%)</th><th title="Kurven-Pin: die Etappe fliegt einen Bogen, den der Pin im Graphen formt">Kurve</th><th>ergibt</th><th /></tr>
        </thead>
        <tbody>
          {stages.map((st, i) => (
            <tr key={i} className={selected === i ? 'selected' : ''} onClick={() => setSelected(i)}>
              <td>
                <input className="profile-name" value={st.name} aria-label={`Etappe ${i + 1}: Name`} onChange={(e) => patch(i, { name: stageName(e.target.value) })} />
              </td>
              <td>
                {st.ground ? <span className="muted">Bahn</span> : (
                  <select value={st.steer} aria-label={`${st.name}: Lenkung`} title={STEER_HINT[st.steer]} onChange={(e) => patch(i, { steer: e.target.value as StageSteer })}>
                    {(Object.keys(STEER_LABEL) as StageSteer[]).map((k) => <option key={k} value={k}>{STEER_LABEL[k]}</option>)}
                  </select>
                )}
              </td>
              <td>{st.flexible ? <span className="muted">–</span> : <input type="checkbox" checked={st.ground} aria-label={`${st.name}: Boden`} onChange={(e) => patch(i, { ground: e.target.checked })} />}</td>
              <td>{st.flexible ? <span className="muted">Rest der Strecke</span> : <Num value={st.length / 100} onCommit={(n) => patch(i, { length: Math.round(n * 100) })} label={`${st.name}: Länge`} />}</td>
              <td>{st.ground ? <span className="muted">0</span> : <Num value={st.endHeight / 100} onCommit={(n) => patch(i, { endHeight: Math.round(n * 100) })} label={`${st.name}: Höhe`} />}</td>
              <td><Num value={st.smooth * 100} max={100} onCommit={(n) => patch(i, { smooth: Math.min(n, 100) / 100 })} label={`${st.name}: Glättung`} /></td>
              <td>{st.ground ? <span className="muted">–</span> : <input type="checkbox" checked={st.curve} aria-label={`${st.name}: Kurve`} onChange={(e) => patch(i, e.target.checked ? { curve: true, curveAt: 0.5, curveHeight: Math.round((startHeight(i) + st.endHeight) / 2 / 100) * 100 } : { curve: false })} />}</td>
              <td className="muted">{derived(stages, i)}</td>
              <td className="profile-actions">
                <button type="button" title="nach oben" disabled={i === 0} onClick={() => move(i, -1)}>↑</button>
                <button type="button" title="nach unten" disabled={i === stages.length - 1} onClick={() => move(i, 1)}>↓</button>
                <button type="button" title="Etappe danach einfügen" onClick={() => insertAt(i + 1)}>+</button>
                <button type="button" title={st.flexible ? 'Der Reiseflug bleibt immer drin' : 'Etappe löschen'} disabled={st.flexible} onClick={() => remove(i)}>✕</button>
              </td>
            </tr>
          ))}
        </tbody>
      </table>

      <table className="profile-table profile-speeds">
        <thead>
          <tr><th>Tempo-Punkt</th><th>in Etappe</th><th>Stelle (%)</th><th>Tempo (m/s)</th><th /></tr>
        </thead>
        <tbody>
          {speeds.map((pt, i) => (
            <tr key={i} className={selectedPoint === i ? 'selected' : ''} onClick={() => setSelectedPoint(i)}>
              <td className="muted">{i + 1}</td>
              <td>
                <select value={pt.stage} aria-label={`Tempo-Punkt ${i + 1}: Etappe`} onChange={(e) => patchPoint(i, { stage: Number(e.target.value) })}>
                  {stages.map((st, k) => <option key={k} value={k}>{st.name}</option>)}
                </select>
              </td>
              <td><Num value={pt.at * 100} max={100} onCommit={(n) => patchPoint(i, { at: Math.min(n, 100) / 100 })} label={`Tempo-Punkt ${i + 1}: Stelle`} /></td>
              <td><Num value={pt.speed / 100} onCommit={(n) => patchPoint(i, { speed: Math.round(n * 100) })} label={`Tempo-Punkt ${i + 1}: Tempo`} /></td>
              <td className="profile-actions">
                <button type="button" title="Tempo-Punkt löschen" onClick={() => removePoint(i)}>✕</button>
              </td>
            </tr>
          ))}
          <tr>
            <td colSpan={5}>
              <button
                type="button"
                onClick={() => {
                  // neuer Punkt in der Mitte der gewählten Etappe, Tempo wie die Kurve dort
                  const stage = selected ?? flex;
                  const x = xs[stage]! + (xs[stage + 1]! - xs[stage]!) / 2;
                  addPoint(stage, 0.5, speedAt(profile, starts, widths, x));
                }}
              >
                + Tempo-Punkt
              </button>
            </td>
          </tr>
        </tbody>
      </table>
      <p className="muted profile-foot">
        Höhe und Tempo folgen glatten Kurven durch die Punkte, ohne Knick an den Etappengrenzen und ohne über einen Punkt hinauszuschießen. Zwischen zwei Tempo-Punkten beschleunigt oder bremst das Flugzeug gleichmäßig.
        Höhen vor dem Reiseflug gelten über der Startbahn, danach über der Zielbahn. Ab der ersten Etappe mit <em>Bahnachse</em> nach dem Reiseflug fliegt das Flugzeug gerade auf die Landebahn zu.
      </p>
    </div>
  );
}

/** Steig- oder Sinkwinkel. */
function derived(stages: FlightStage[], i: number): string {
  const st = stages[i]!;
  const prev = stages[i - 1];
  if (st.flexible) return 'Länge = Rest der Strecke';
  if (st.ground) return st.length <= 1 ? 'Länge 0: sofort' : 'auf der Bahn';
  const h0 = prev && !prev.ground ? prev.endHeight : 0;
  const rise = st.endHeight - h0;
  if (st.length <= 1) return rise === 0 ? 'Länge 0: sofort' : rise > 0 ? 'senkrecht steigen' : 'senkrecht sinken';
  return `${rise >= 0 ? 'Steigen' : 'Sinken'} ${fmtAngle(Math.abs(rise), st.length)}`;
}

function Num({ value, onCommit, label, max }: { value: number; onCommit: (n: number) => void; label: string; max?: number }) {
  return (
    <input
      type="number"
      step="any"
      min={0}
      max={max}
      aria-label={label}
      value={Number(value.toFixed(2))}
      onChange={(e) => {
        const n = e.target.valueAsNumber;
        if (Number.isFinite(n) && n >= 0) onCommit(n);
      }}
    />
  );
}
