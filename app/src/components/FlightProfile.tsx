import { Fragment, useRef, useState, type PointerEvent as ReactPointerEvent } from 'react';
import { parseFlightStages, profileNeeds, serializeFlightStages, stageName, type FlightStage, type ParamValue, type StageSteer } from '@bcs/core';

/**
 * Graph für das Flugprofil des Flugzeugs (Baustein ac_core, editor "flugprofil").
 * Unten die Etappen als Balken mit Pins für die Länge, darüber Höhe und Tempo am Ende jeder Etappe als ziehbare Punkte.
 * Etappen lassen sich einfügen, löschen, verschieben, umbenennen, Lenkung und „Boden“ umschalten. Der Wert ist der
 * Parameter „stages“ (JSON), im erzeugten Code die Standardwerte von FlightStages.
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
const SPD_H = 100;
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

type DragField = 'length' | 'endHeight' | 'endSpeed';

interface Drag {
  index: number;
  field: DragField;
  axis: 'x' | 'y';
  /** +1: größer nach rechts bzw. oben, -1: nach links. */
  sign: number;
  startClient: number;
  startValue: number;
  /** cm (bzw. cm/s) pro viewBox-Pixel. */
  perPx: number;
  max: number;
  frozen: Scales;
}

function scalesFor(stages: FlightStage[]): Scales {
  const total = stages.reduce((sum, st) => sum + (st.flexible ? 0 : st.length), 0);
  return {
    sx: (RIGHT - LEFT) / (Math.max(total, 1) * 1.35),
    altMax: Math.max(...stages.map((st) => st.endHeight), 100) * 1.25,
    spdMax: Math.max(...stages.map((st) => st.endSpeed), 10) * 1.25,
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

export function FlightProfile({ values, onChange }: {
  values: Record<string, ParamValue>;
  onChange: (key: string, value: ParamValue) => void;
}) {
  const svgRef = useRef<SVGSVGElement>(null);
  const [drag, setDrag] = useState<Drag | null>(null);
  const [selected, setSelected] = useState<number | null>(null);
  const stages = parseFlightStages(values.stages);
  const needs = profileNeeds(stages);
  const flex = stages.findIndex((st) => st.flexible);
  const s = drag?.frozen ?? scalesFor(stages);
  const xs = edges(stages, s);
  const yAlt = (cm: number) => ALT_TOP + ALT_H * (1 - cm / s.altMax);
  const ySpd = (cms: number) => SPD_TOP + SPD_H * (1 - cms / s.spdMax);

  const commit = (next: FlightStage[]) => onChange('stages', serializeFlightStages(next));
  const patch = (index: number, change: Partial<FlightStage>) => commit(stages.map((st, i) => (i === index ? { ...st, ...change } : st)));
  const insertAt = (at: number) => {
    const before = stages[at - 1];
    const after = stages[at];
    // Höhe und Tempo wie das Ende der vorigen Etappe, Lenkung passend zur Stelle
    const st: FlightStage = {
      name: newStageName(stages),
      ground: false,
      flexible: false,
      steer: at <= flex ? 'Straight' : before?.steer === 'Runway' && !before.flexible ? 'Runway' : 'Destination',
      length: 50000,
      endHeight: before && !before.ground ? before.endHeight : (after?.endHeight ?? 0),
      endSpeed: before?.endSpeed ?? after?.endSpeed ?? 0,
    };
    commit([...stages.slice(0, at), st, ...stages.slice(at)]);
    setSelected(at);
  };
  const remove = (index: number) => {
    if (stages[index]?.flexible) return;
    commit(stages.filter((_, i) => i !== index));
    setSelected(null);
  };
  const move = (index: number, dir: -1 | 1) => {
    const to = index + dir;
    if (to < 0 || to >= stages.length) return;
    const next = [...stages];
    [next[index], next[to]] = [next[to]!, next[index]!];
    commit(next);
    setSelected(to);
  };

  /** viewBox-Pixel pro Bildschirmpixel. */
  const viewPerScreen = () => {
    const rect = svgRef.current?.getBoundingClientRect();
    return rect && rect.width > 0 ? W / rect.width : 1;
  };

  const start = (e: ReactPointerEvent<SVGElement>, index: number, field: DragField, sign: number) => {
    e.preventDefault();
    e.stopPropagation();
    e.currentTarget.setPointerCapture(e.pointerId);
    const frozen = scalesFor(stages);
    const axis = field === 'length' ? 'x' : 'y';
    const perPx = field === 'length' ? 1 / frozen.sx : field === 'endSpeed' ? frozen.spdMax / SPD_H : frozen.altMax / ALT_H;
    // Längen nur so weit, dass der Reiseflug sichtbar bleibt
    const room = (xs[flex + 1]! - xs[flex]! - MIN_CRUISE_PX) / frozen.sx;
    const max = field === 'length' ? stages[index]!.length + Math.max(room, 0) : Number.POSITIVE_INFINITY;
    setSelected(index);
    setDrag({ index, field, axis, sign, startClient: axis === 'x' ? e.clientX : e.clientY, startValue: stages[index]![field], perPx, max, frozen });
  };

  const onMove = (e: ReactPointerEvent<SVGElement>) => {
    if (!drag) return;
    const client = drag.axis === 'x' ? e.clientX : e.clientY;
    // Bildschirm-y wächst nach unten, Werte nach oben
    const deltaPx = (client - drag.startClient) * viewPerScreen() * (drag.axis === 'y' ? -1 : 1) * drag.sign;
    const next = Math.min(Math.max(drag.startValue + deltaPx * drag.perPx, 0), drag.max);
    const rounded = drag.field === 'endSpeed' ? Math.round(next / 10) * 10 : Math.round(next / 100) * 100;
    if (rounded !== stages[drag.index]![drag.field]) patch(drag.index, { [drag.field]: rounded });
  };

  const end = () => setDrag(null);

  const handle = (index: number, field: DragField, cx: number, cy: number, sign: number, title: string, shape: 'dot' | 'pin') => (
    <g
      key={`${field}-${index}`}
      className={`profile-handle ${drag?.index === index && drag.field === field ? 'active' : ''} ${field === 'length' ? 'h' : 'v'}`}
      onPointerDown={(e) => start(e, index, field, sign)}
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

  // Punkte der Linien: Ende jeder Etappe, der Reiseflug als Plateau über seine ganze Breite
  const altPts: [number, number][] = [[xs[0]!, 0]];
  const spdPts: [number, number][] = [[xs[0]!, 0]];
  stages.forEach((st, i) => {
    const h = st.ground ? 0 : st.endHeight;
    if (st.flexible) {
      altPts.push([xs[i]!, h], [xs[i + 1]!, h]);
      spdPts.push([xs[i]!, st.endSpeed], [xs[i + 1]!, st.endSpeed]);
    } else {
      altPts.push([xs[i + 1]!, h]);
      spdPts.push([xs[i + 1]!, st.endSpeed]);
    }
  });
  const path = (pts: [number, number][], y: (n: number) => number) => pts.map(([x, n], i) => `${i ? 'L' : 'M'}${x.toFixed(1)},${y(n).toFixed(1)}`).join(' ');
  const narrow = stages.map((st, i) => xs[i + 1]! - xs[i]! < st.name.length * 6.2);
  // Wertebeschriftungen, die zu nah an der vorigen stehen, entfallen (der Punkt bleibt)
  const pointX = (i: number) => (stages[i]!.flexible ? (xs[i]! + xs[i + 1]!) / 2 : xs[i + 1]!);
  const spaced = (skip: (i: number) => boolean) => {
    let last = -Infinity;
    return stages.map((_, i) => {
      if (skip(i)) return false;
      const ok = pointX(i) - last >= 38;
      if (ok) last = pointX(i);
      return ok;
    });
  };
  const altLabel = spaced((i) => stages[i]!.ground);
  const spdLabel = spaced((i) => stages[i]!.endSpeed <= 0);
  /** Höhe, mit der eine Etappe beginnt: Ende der vorigen. */
  const startHeight = (i: number) => (i > 0 && !stages[i - 1]!.ground ? stages[i - 1]!.endHeight : 0);

  return (
    <div className="profile">
      <div className="profile-head">
        <strong>Flugprofil</strong>
        <span className="muted">Pins an den Balken = Länge, Punkte = Höhe und Tempo am Ende der Etappe, + fügt eine Etappe ein. Die Werte werden die Standardwerte der Klasse.</span>
      </div>
      <svg ref={svgRef} viewBox={`0 0 ${W} ${H}`} className="profile-graph" role="img" aria-label="Flugprofil: Höhe, Geschwindigkeit und Etappen">
        {stages.map((st, i) => (
          <rect key={`band-${i}`} x={xs[i]} y={ALT_TOP} width={Math.max(xs[i + 1]! - xs[i]!, 0)} height={BAR_TOP - ALT_TOP - 8} className={`profile-band ${i % 2 ? 'odd' : ''} ${selected === i ? 'selected' : ''}`} />
        ))}

        {/* Höhe */}
        <text x={8} y={ALT_TOP + 10} className="profile-axis">Höhe</text>
        <line x1={LEFT} x2={RIGHT} y1={yAlt(0)} y2={yAlt(0)} className="profile-ground" />
        <path d={path(altPts, yAlt)} className="profile-line alt" />
        {stages.map((st, i) => {
          if (st.ground) return null;
          const a = xs[i]!;
          const b = xs[i + 1]!;
          const x = st.flexible ? (a + b) / 2 : b;
          return (
            <Fragment key={`alt-${i}`}>
              {!st.flexible && b - a > 40 && (
                <text x={(a + b) / 2} y={yAlt((startHeight(i) + st.endHeight) / 2) - 8} className="profile-note">{fmtAngle(st.endHeight - startHeight(i), st.length)}</text>
              )}
              {altLabel[i] && <text x={x} y={yAlt(st.endHeight) - 12} className="profile-value">{st.flexible ? `Reiseflughöhe ${fmtAlt(st.endHeight)}` : fmtAlt(st.endHeight)}</text>}
              {handle(i, 'endHeight', x, yAlt(st.endHeight), 1, `${st.name}: Höhe am Ende`, 'dot')}
            </Fragment>
          );
        })}

        {/* Geschwindigkeit */}
        <text x={8} y={SPD_TOP + 10} className="profile-axis">Tempo</text>
        <line x1={LEFT} x2={RIGHT} y1={ySpd(0)} y2={ySpd(0)} className="profile-ground" />
        <path d={path(spdPts, ySpd)} className="profile-line spd" />
        {stages.map((st, i) => {
          const x = st.flexible ? (xs[i]! + xs[i + 1]!) / 2 : xs[i + 1]!;
          return (
            <Fragment key={`spd-${i}`}>
              {spdLabel[i] && <text x={x} y={ySpd(st.endSpeed) - 10} className="profile-value spd">{fmtSpd(st.endSpeed)}</text>}
              {handle(i, 'endSpeed', x, ySpd(st.endSpeed), 1, `${st.name}: Tempo am Ende`, 'dot')}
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
          return handle(i, 'length', pre ? xs[i + 1]! : xs[i]!, BAR_TOP - 4, pre ? 1 : -1, `${st.name}: Länge`, 'pin');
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
          <tr><th>Etappe</th><th>Lenkung</th><th>Boden</th><th>Länge (m)</th><th>Höhe am Ende (m)</th><th>Tempo am Ende (m/s)</th><th>ergibt</th><th /></tr>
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
              <td><Num value={st.endSpeed / 100} onCommit={(n) => patch(i, { endSpeed: Math.round(n * 100) })} label={`${st.name}: Tempo`} /></td>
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
      <p className="profile-needs">
        Das Profil braucht: Steigen bis {fmtSpd(needs.climb)}, Sinken bis {fmtSpd(needs.descent)}, Tempowechsel bis {(needs.acceleration / 100).toLocaleString('de-DE', { maximumFractionDigits: 1 })} m/s².
        {values.limitsFromProfile === false
          ? ' „Grenzen ans Flugprofil anpassen“ ist aus: ClimbRate, DescentRate und AirAcceleration müssen mindestens so hoch sein, sonst schafft das Flugzeug den Graphen nicht.'
          : ' Die Klasse hebt ClimbRate, DescentRate und AirAcceleration beim Start eines Flugs darauf an (plus ein Viertel Reserve).'}
      </p>
      <p className="muted profile-foot">
        Höhen vor dem Reiseflug gelten über der Startbahn, danach über der Zielbahn. Jede Etappe beginnt mit Höhe und Tempo, mit denen die vorige endet.
        Ab der ersten Etappe mit <em>Bahnachse</em> nach dem Reiseflug fliegt das Flugzeug gerade auf die Landebahn zu.
      </p>
    </div>
  );
}

/** Steig- oder Sinkwinkel, am Boden Beschleunigung bzw. Bremsen. */
function derived(stages: FlightStage[], i: number): string {
  const st = stages[i]!;
  const prev = stages[i - 1];
  const v0 = prev?.endSpeed ?? 0;
  if (st.flexible) return 'Länge = Rest der Strecke';
  if (st.ground) {
    if (st.length <= 1) return 'Länge 0: sofort';
    const a = (st.endSpeed ** 2 - v0 ** 2) / (2 * st.length) / 100;
    return `${a >= 0 ? 'Beschleunigen' : 'Bremsen'} ${Math.abs(a).toLocaleString('de-DE', { maximumFractionDigits: 1 })} m/s²`;
  }
  const h0 = prev && !prev.ground ? prev.endHeight : 0;
  const rise = st.endHeight - h0;
  return `${rise >= 0 ? 'Steigen' : 'Sinken'} ${fmtAngle(Math.abs(rise), st.length)}`;
}

function Num({ value, onCommit, label }: { value: number; onCommit: (n: number) => void; label: string }) {
  return (
    <input
      type="number"
      step="any"
      min={0}
      aria-label={label}
      value={Number(value.toFixed(2))}
      onChange={(e) => {
        const n = e.target.valueAsNumber;
        if (Number.isFinite(n) && n >= 0) onCommit(n);
      }}
    />
  );
}
