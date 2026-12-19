import { useRef, useState, type PointerEvent as ReactPointerEvent } from 'react';
import type { ParamDef, ParamValue } from '@bcs/core';

/**
 * Graph für das Flugprofil des Flugzeugs (Baustein ac_core, editor "flugprofil").
 * Unten die Etappen als Balken, deren Länge sich an Pins ziehen lässt, darüber Höhe und Geschwindigkeit
 * mit ziehbaren Punkten. Alle Werte sind normale Parameter des Bausteins in cm und cm/s, sie werden die
 * Standardwerte der Properties im erzeugten Code.
 */

/** Parameter, die der Graph einstellt. Die übrigen Parameter des Bausteins zeigt die App als Felder. */
export const FLIGHT_PROFILE_KEYS = [
  'takeoffRoll', 'takeoffSpeed', 'initialClimbDistance', 'initialClimbHeight', 'climbDistance', 'climbSpeed',
  'cruiseAltitude', 'cruiseSpeed', 'descentDistance', 'approachSpeed', 'finalApproachDistance', 'finalApproachHeight',
  'landingSpeed', 'rolloutDistance',
] as const;

type Key = (typeof FLIGHT_PROFILE_KEYS)[number];
type Values = Record<Key, number>;

const STAGES: { label: string; len?: Key; side: 'pre' | 'cruise' | 'post'; color: string }[] = [
  { label: 'Start', len: 'takeoffRoll', side: 'pre', color: '#6b7a90' },
  { label: 'Anfangssteigflug', len: 'initialClimbDistance', side: 'pre', color: '#4f9cff' },
  { label: 'Steigflug', len: 'climbDistance', side: 'pre', color: '#3b82f6' },
  { label: 'Reiseflug', side: 'cruise', color: '#2a313b' },
  { label: 'Sinkflug', len: 'descentDistance', side: 'post', color: '#f2b84b' },
  { label: 'Endanflug', len: 'finalApproachDistance', side: 'post', color: '#e8954a' },
  { label: 'Ausrollen', len: 'rolloutDistance', side: 'post', color: '#6b7a90' },
];

// Maße der Zeichnung in viewBox-Pixeln
const W = 780;
const LEFT = 64;
const RIGHT = W - 20;
const ALT_TOP = 18;
const ALT_H = 160;
const SPD_TOP = ALT_TOP + ALT_H + 26;
const SPD_H = 100;
const BAR_TOP = SPD_TOP + SPD_H + 22;
const BAR_H = 26;
const H = BAR_TOP + BAR_H + 40;
const MIN_CRUISE_PX = 36;

/** Rundung beim Ziehen: Längen und Höhen auf 1 m, Geschwindigkeiten auf 0,1 m/s. */
const roundFor = (key: Key, v: number) => (key.endsWith('Speed') ? Math.round(v / 10) * 10 : Math.round(v / 100) * 100);

const fmtLen = (cm: number) => (cm >= 100000 ? `${(cm / 100000).toLocaleString('de-DE', { maximumFractionDigits: 1 })} km` : `${Math.round(cm / 100)} m`);
const fmtAlt = (cm: number) => `${Math.round(cm / 100).toLocaleString('de-DE')} m`;
const fmtSpd = (cms: number) => `${(cms / 100).toLocaleString('de-DE', { maximumFractionDigits: 1 })} m/s`;
const fmtAngle = (rise: number, run: number) => run <= 1 ? (rise > 0 ? 'Sprung' : '0°') : `${((Math.atan2(rise, Math.max(run, 1)) * 180) / Math.PI).toLocaleString('de-DE', { maximumFractionDigits: 1 })}°`;

interface Scales {
  /** Pixel pro cm entlang der Strecke. */
  sx: number;
  altMax: number;
  spdMax: number;
}

interface Drag {
  key: Key;
  axis: 'x' | 'y';
  /** +1: größer nach rechts bzw. oben, -1: nach links. */
  sign: number;
  startClient: number;
  startValue: number;
  /** cm (bzw. cm/s) pro viewBox-Pixel. */
  perPx: number;
  min: number;
  max: number;
  frozen: Scales;
}

function scalesFor(v: Values): Scales {
  const total = v.takeoffRoll + v.initialClimbDistance + v.climbDistance + v.descentDistance + v.finalApproachDistance + v.rolloutDistance;
  return {
    sx: (RIGHT - LEFT) / (Math.max(total, 1) * 1.35),
    altMax: Math.max(v.cruiseAltitude, v.initialClimbHeight, v.finalApproachHeight, 100) * 1.25,
    spdMax: Math.max(v.cruiseSpeed, v.takeoffSpeed, v.climbSpeed, v.approachSpeed, v.landingSpeed, 10) * 1.25,
  };
}

function layout(v: Values, s: Scales) {
  // Etappen vor dem Reiseflug hängen links, danach rechts, der Reiseflug füllt die Mitte
  const x1 = LEFT + v.takeoffRoll * s.sx;
  const x2 = x1 + v.initialClimbDistance * s.sx;
  const x3 = x2 + v.climbDistance * s.sx;
  const x6 = RIGHT - v.rolloutDistance * s.sx;
  const x5 = x6 - v.finalApproachDistance * s.sx;
  const x4 = x5 - v.descentDistance * s.sx;
  return [LEFT, x1, x2, x3, x4, x5, x6, RIGHT];
}

export function FlightProfile({ values, defs, onChange }: {
  values: Record<string, ParamValue>;
  defs: ParamDef[];
  onChange: (key: string, value: number) => void;
}) {
  const svgRef = useRef<SVGSVGElement>(null);
  const [drag, setDrag] = useState<Drag | null>(null);
  const v = Object.fromEntries(FLIGHT_PROFILE_KEYS.map((k) => [k, Number(values[k] ?? 0)])) as Values;
  const minOf = (key: Key) => defs.find((d) => d.key === key)?.min ?? 0;
  const s = drag?.frozen ?? scalesFor(v);
  const xs = layout(v, s);
  const [x0, x1, x2, x3, x4, x5, x6, x7] = xs as [number, number, number, number, number, number, number, number];
  const yAlt = (cm: number) => ALT_TOP + ALT_H * (1 - cm / s.altMax);
  const ySpd = (cms: number) => SPD_TOP + SPD_H * (1 - cms / s.spdMax);

  const alt: [number, number][] = [[x0, 0], [x1, 0], [x2, v.initialClimbHeight], [x3, v.cruiseAltitude], [x4, v.cruiseAltitude], [x5, v.finalApproachHeight], [x6, 0], [x7, 0]];
  const spd: [number, number][] = [[x0, 0], [x1, v.takeoffSpeed], [x2, v.climbSpeed], [x3, v.cruiseSpeed], [x4, v.cruiseSpeed], [x5, v.approachSpeed], [x6, v.landingSpeed], [x7, 0]];

  /** viewBox-Pixel pro Bildschirmpixel. */
  const viewPerScreen = () => {
    const rect = svgRef.current?.getBoundingClientRect();
    return rect && rect.width > 0 ? W / rect.width : 1;
  };

  const start = (e: ReactPointerEvent<SVGElement>, key: Key, axis: 'x' | 'y', sign: number) => {
    e.preventDefault();
    e.currentTarget.setPointerCapture(e.pointerId);
    const frozen = scalesFor(v);
    let perPx = 1 / frozen.sx;
    if (axis === 'y') perPx = (key.endsWith('Speed') ? frozen.spdMax / SPD_H : frozen.altMax / ALT_H);
    // Längen nur so weit, dass der Reiseflug sichtbar bleibt
    const room = (x4 - x3 - MIN_CRUISE_PX) / frozen.sx;
    const max = axis === 'x' ? v[key] + Math.max(room, 0) : Number.POSITIVE_INFINITY;
    setDrag({ key, axis, sign, startClient: axis === 'x' ? e.clientX : e.clientY, startValue: v[key], perPx, min: minOf(key), max, frozen });
  };

  const move = (e: ReactPointerEvent<SVGElement>) => {
    if (!drag) return;
    const client = drag.axis === 'x' ? e.clientX : e.clientY;
    // Bildschirm-y wächst nach unten, Werte nach oben
    const deltaPx = (client - drag.startClient) * viewPerScreen() * (drag.axis === 'y' ? -1 : 1) * drag.sign;
    const next = Math.min(Math.max(drag.startValue + deltaPx * drag.perPx, drag.min), drag.max);
    const rounded = roundFor(drag.key, next);
    if (rounded !== v[drag.key]) onChange(drag.key, rounded);
  };

  const end = () => setDrag(null);

  const handle = (key: Key, cx: number, cy: number, axis: 'x' | 'y', sign: number, title: string, shape: 'dot' | 'pin') => (
    <g
      key={`${key}-${cx}`}
      className={`profile-handle ${drag?.key === key ? 'active' : ''} ${axis === 'x' ? 'h' : 'v'}`}
      onPointerDown={(e) => start(e, key, axis, sign)}
      onPointerMove={move}
      onPointerUp={end}
      onPointerCancel={end}
    >
      <title>{title}</title>
      {shape === 'dot' ? <circle cx={cx} cy={cy} r={6} /> : <rect x={cx - 4} y={cy - 4} width={8} height={BAR_H + 8} rx={3} />}
      {/* größere, unsichtbare Fläche zum Greifen */}
      <circle cx={cx} cy={shape === 'dot' ? cy : cy + BAR_H / 2} r={13} className="grip" />
    </g>
  );

  const narrow = STAGES.map((st, i) => xs[i + 1]! - xs[i]! < st.label.length * 6.2);

  const path = (pts: [number, number][], y: (n: number) => number) => pts.map(([x, n], i) => `${i ? 'L' : 'M'}${x.toFixed(1)},${y(n).toFixed(1)}`).join(' ');

  // Winkel und Beschleunigungen, die sich aus den Werten ergeben
  const descentRise = v.cruiseAltitude - v.finalApproachHeight;
  const derived = [
    v.takeoffRoll > 1 ? `Beschleunigung ${(v.takeoffSpeed ** 2 / (2 * v.takeoffRoll) / 100).toLocaleString('de-DE', { maximumFractionDigits: 1 })} m/s²` : 'Länge 0: hebt sofort ab',
    `Steigwinkel ${fmtAngle(v.initialClimbHeight, v.initialClimbDistance)}`,
    `Steigwinkel ${fmtAngle(v.cruiseAltitude - v.initialClimbHeight, v.climbDistance)}`,
    'Länge = Rest der Strecke',
    `Sinkwinkel ${fmtAngle(descentRise, v.descentDistance)}`,
    `Gleitpfad ${fmtAngle(v.finalApproachHeight, v.finalApproachDistance)}`,
    v.rolloutDistance > 1 ? `Bremsen ${(v.landingSpeed ** 2 / (2 * v.rolloutDistance) / 100).toLocaleString('de-DE', { maximumFractionDigits: 1 })} m/s²` : 'Länge 0: steht sofort',
  ];

  return (
    <div className="profile">
      <div className="profile-head">
        <strong>Flugprofil</strong>
        <span className="muted">Pins an den Balken ziehen = Länge der Etappe, Punkte = Höhe bzw. Geschwindigkeit. Die Werte werden die Standardwerte der Klasse.</span>
      </div>
      <svg ref={svgRef} viewBox={`0 0 ${W} ${H}`} className="profile-graph" role="img" aria-label="Flugprofil: Höhe, Geschwindigkeit und Etappen">
        {/* Etappen als Hintergrund */}
        {STAGES.map((st, i) => (
          <rect key={st.label} x={xs[i]} y={ALT_TOP} width={Math.max(xs[i + 1]! - xs[i]!, 0)} height={BAR_TOP - ALT_TOP - 8} className={`profile-band ${i % 2 ? 'odd' : ''}`} />
        ))}

        {/* Höhe */}
        <text x={8} y={ALT_TOP + 10} className="profile-axis">Höhe</text>
        <text x={LEFT - 6} y={yAlt(v.cruiseAltitude) + 4} className="profile-axis end">{fmtAlt(v.cruiseAltitude)}</text>
        <line x1={LEFT} x2={RIGHT} y1={yAlt(0)} y2={yAlt(0)} className="profile-ground" />
        <path d={path(alt, yAlt)} className="profile-line alt" />
        <text x={(x1 + x2) / 2} y={yAlt(v.initialClimbHeight / 2) - 8} className="profile-note">{fmtAngle(v.initialClimbHeight, v.initialClimbDistance)}</text>
        <text x={(x2 + x3) / 2} y={yAlt((v.initialClimbHeight + v.cruiseAltitude) / 2) - 8} className="profile-note">{fmtAngle(v.cruiseAltitude - v.initialClimbHeight, v.climbDistance)}</text>
        <text x={(x4 + x5) / 2} y={yAlt((v.cruiseAltitude + v.finalApproachHeight) / 2) - 8} className="profile-note">{fmtAngle(descentRise, v.descentDistance)}</text>
        <text x={(x5 + x6) / 2} y={yAlt(v.finalApproachHeight / 2) - 8} className="profile-note">{fmtAngle(v.finalApproachHeight, v.finalApproachDistance)}</text>
        <text x={x2} y={yAlt(v.initialClimbHeight) - 12} className="profile-value">{fmtAlt(v.initialClimbHeight)}</text>
        <text x={(x3 + x4) / 2} y={yAlt(v.cruiseAltitude) - 10} className="profile-value">Reiseflughöhe {fmtAlt(v.cruiseAltitude)}</text>
        <text x={x5} y={yAlt(v.finalApproachHeight) - 12} className="profile-value">{fmtAlt(v.finalApproachHeight)}</text>
        {handle('initialClimbHeight', x2, yAlt(v.initialClimbHeight), 'y', 1, 'Höhe am Ende des Anfangssteigflugs', 'dot')}
        {handle('cruiseAltitude', x3, yAlt(v.cruiseAltitude), 'y', 1, 'Reiseflughöhe', 'dot')}
        {handle('cruiseAltitude', x4, yAlt(v.cruiseAltitude), 'y', 1, 'Reiseflughöhe', 'dot')}
        {handle('finalApproachHeight', x5, yAlt(v.finalApproachHeight), 'y', 1, 'Höhe am Beginn des Endanflugs', 'dot')}

        {/* Geschwindigkeit */}
        <text x={8} y={SPD_TOP + 10} className="profile-axis">Tempo</text>
        <line x1={LEFT} x2={RIGHT} y1={ySpd(0)} y2={ySpd(0)} className="profile-ground" />
        <path d={path(spd, ySpd)} className="profile-line spd" />
        {([
          ['takeoffSpeed', x1, 'Abhebegeschwindigkeit'],
          ['climbSpeed', x2, 'Geschwindigkeit am Beginn des Steigflugs'],
          ['cruiseSpeed', x3, 'Reisegeschwindigkeit'],
          ['cruiseSpeed', x4, 'Reisegeschwindigkeit'],
          ['approachSpeed', x5, 'Geschwindigkeit am Beginn des Endanflugs'],
          ['landingSpeed', x6, 'Aufsetzgeschwindigkeit'],
        ] as [Key, number, string][]).map(([key, x, title]) => (
          <g key={`${key}-${x}`}>
            {x !== x4 && <text x={x} y={ySpd(v[key]) - 10} className="profile-value spd">{fmtSpd(v[key])}</text>}
            {handle(key, x, ySpd(v[key]), 'y', 1, title, 'dot')}
          </g>
        ))}

        {/* Etappen als Balken mit Pins */}
        {STAGES.map((st, i) => {
          const a = xs[i]!;
          const b = xs[i + 1]!;
          // Neben schmalen Etappen rückt jede zweite Beschriftung in eine zweite Zeile
          const row = i % 2 === 1 && (narrow[i] || narrow[i - 1] || narrow[i + 1]) ? 1 : 0;
          return (
            <g key={st.label}>
              <rect x={a + 1} y={BAR_TOP} width={Math.max(b - a - 2, 0)} height={BAR_H} rx={4} fill={st.color} className={`profile-bar ${st.side}`} />
              <text x={(a + b) / 2} y={BAR_TOP + BAR_H + 15 + row * 13} className="profile-bar-label">{st.label}</text>
              {b - a > 46 && <text x={(a + b) / 2} y={BAR_TOP + BAR_H / 2 + 4} className="profile-bar-len">{st.len ? fmtLen(v[st.len]) : 'Rest'}</text>}
            </g>
          );
        })}
        {handle('takeoffRoll', x1, BAR_TOP - 4, 'x', 1, 'Länge des Startlaufs', 'pin')}
        {handle('initialClimbDistance', x2, BAR_TOP - 4, 'x', 1, 'Länge des Anfangssteigflugs', 'pin')}
        {handle('climbDistance', x3, BAR_TOP - 4, 'x', 1, 'Länge des Steigflugs', 'pin')}
        {handle('descentDistance', x4, BAR_TOP - 4, 'x', -1, 'Länge des Sinkflugs', 'pin')}
        {handle('finalApproachDistance', x5, BAR_TOP - 4, 'x', -1, 'Länge des Endanflugs', 'pin')}
        {handle('rolloutDistance', x6, BAR_TOP - 4, 'x', -1, 'Länge des Ausrollens', 'pin')}
      </svg>

      <table className="profile-table">
        <thead>
          <tr><th>Etappe</th><th>Länge (m)</th><th>Höhe am Ende (m)</th><th>Tempo am Ende (m/s)</th><th>ergibt</th></tr>
        </thead>
        <tbody>
          {([
            ['Start', 'takeoffRoll', null, 'takeoffSpeed'],
            ['Anfangssteigflug', 'initialClimbDistance', 'initialClimbHeight', 'climbSpeed'],
            ['Steigflug', 'climbDistance', null, null],
            ['Reiseflug', null, 'cruiseAltitude', 'cruiseSpeed'],
            ['Sinkflug', 'descentDistance', 'finalApproachHeight', 'approachSpeed'],
            ['Endanflug', 'finalApproachDistance', null, 'landingSpeed'],
            ['Ausrollen', 'rolloutDistance', null, null],
          ] as [string, Key | null, Key | null, Key | null][]).map(([label, len, height, speed], i) => (
            <tr key={label}>
              <td>{label}</td>
              <td>{len ? <Num value={v[len] / 100} min={minOf(len) / 100} onCommit={(n) => onChange(len, Math.round(n * 100))} label={`${label}: Länge`} /> : <span className="muted">Rest der Strecke</span>}</td>
              <td>{height ? <Num value={v[height] / 100} min={0} onCommit={(n) => onChange(height, Math.round(n * 100))} label={`${label}: Höhe`} /> : <span className="muted">{label === 'Steigflug' ? 'Reiseflughöhe' : '0'}</span>}</td>
              <td>{speed ? <Num value={v[speed] / 100} min={0} onCommit={(n) => onChange(speed, Math.round(n * 100))} label={`${label}: Tempo`} /> : <span className="muted">{label === 'Steigflug' ? 'Reisetempo' : '0'}</span>}</td>
              <td className="muted">{derived[i]}</td>
            </tr>
          ))}
        </tbody>
      </table>
    </div>
  );
}

function Num({ value, min, onCommit, label }: { value: number; min: number; onCommit: (n: number) => void; label: string }) {
  return (
    <input
      type="number"
      step="any"
      min={min}
      aria-label={label}
      value={Number(value.toFixed(2))}
      onChange={(e) => {
        const n = e.target.valueAsNumber;
        if (Number.isFinite(n) && n >= min) onCommit(n);
      }}
    />
  );
}
