import { useEffect, useMemo, useRef, useState } from 'react';
import { useStudio } from '../context';
import { makeAir, mistOf, PLAIN_AIR, sightOf, type Air } from '../living/air';
import { animalMesh, flockSize, podSize } from '../living/animals';
import { awake, landMesh, PEOPLE, planFor, remembered, townLength, townMesh } from '../living/land';
import { drawHarbourDepth, drawMap, drawVisits, type MapValues } from '../living/landMaps';
import { previewCrest } from '../living/bowWave';
import { activeHints, AIR, ANIMALS, BOW_WAVE, defaultsOf, FORESTS, SEA, SHIP_WATER, SKY, TOWNS, WEATHER, type LivingSetting, type LivingSystem, type LivingValues } from '../living/settings';
import { ABOVE, AROUND, AT_SHORE, BACK, BESIDE, BOW, IN_FLOCK, NEAR, OVER_TOWN, SeaScene, skyView, STERN, TO_LAND, type View } from '../living/seaScene';
import { COURSE, levelAt, makeSea, rideOf, type Sea } from '../living/seaWaves';
import { besideHull, knots, makeShipWater, tearing, trailLasts, underway, type ShipWater } from '../living/shipWater';
import { KINDS, scaleWeather, skyAtHour, type Kind, type Weather } from '../living/weather';

const WEATHERS: { name: string; kind: Kind }[] = [
  { name: 'Klar', kind: 'Clear' },
  { name: 'Heiter', kind: 'Fair' },
  { name: 'Wolkig', kind: 'Cloudy' },
  { name: 'Regen', kind: 'Rain' },
  { name: 'Gewitter', kind: 'Thunder' },
  { name: 'Sturm', kind: 'Storm' },
  { name: 'Nebel', kind: 'Fog' },
  { name: 'Schnee', kind: 'Snow' },
];
/** Für Meer und Schiff zählt nur, wie stark es weht. */
const WINDS = WEATHERS.filter((w) => ['Clear', 'Cloudy', 'Rain', 'Storm'].includes(w.kind));
const HOURS = [
  { name: 'Morgen', hour: 5.5 },
  { name: 'Mittag', hour: 12 },
  { name: 'Abend', hour: 18.5 },
  { name: 'Nacht', hour: 23 },
];
const LATITUDES = [
  { name: 'Karibik', latitude: 15 },
  { name: 'Nordsee', latitude: 54 },
  { name: 'Nordkap', latitude: 71 },
];
const DIRECTIONS = [
  { name: 'Osten', view: skyView(115) },
  { name: 'Süden', view: skyView(180) },
  { name: 'Westen', view: skyView(275) },
  { name: 'Norden', view: skyView(0) },
];
/** Tag der Vorschau, solange „Tag im Jahr“ auf heute steht: 1. Mai, da ist Vollmond. */
const SAMPLE_DAY = 121;
const PLACES = [
  { name: 'Vor der Küste', fetch: 30 },
  { name: 'Offene See', fetch: 300 },
];
const SPEEDS = [
  { name: 'Steht', knots: 0 },
  { name: '10 Knoten', knots: 10 },
  { name: '20 Knoten', knots: 20 },
  { name: '30 Knoten', knots: 30 },
];
const VIEWS = [
  { name: 'Am Bug', view: BOW },
  { name: 'Von oben', view: ABOVE },
  { name: 'Am Heck', view: STERN },
  { name: 'Nach hinten', view: BACK },
];
/** Mitte Juni und Ende Oktober, je mit Anteil der Herbstfarben. */
const SEASONS = [
  { name: 'Sommer', autumn: 0 },
  { name: 'Herbst', autumn: 1 },
];
const GUESTS = [
  { name: 'Delfine', whale: false },
  { name: 'Wal', whale: true },
];
/** Richtung, aus der das Wetter der Vorschau weht. */
const WEATHER_FROM = 255;

interface Test {
  kind: Kind;
  fetch: number;
  knots: number;
  view: number;
  hour: number;
  latitude: number;
  autumn: number;
  whale: boolean;
}

/** Ein Bild der Vorschau. Ohne `water` schwimmt das Schiff nur. */
interface Shown {
  sea: Sea;
  air: Air;
  view: View;
  water?: ShipWater;
  /** Himmel so viele Sekunden später, wenn die Uhr in der Vorschau läuft. */
  later?: (seconds: number) => Air;
  /** Land und Orte. */
  solids?: Float32Array<ArrayBuffer>[];
  /** Tiere zu einem Zeitpunkt. */
  moving?: (time: number) => Float32Array<ArrayBuffer>;
}

/** So lange dauert ein Tag im Spiel. */
function dayLasts(speed: number): string {
  if (speed <= 0) return 'Zeit steht';
  const seconds = 86400 / speed;
  return seconds < 90 ? `${Math.round(seconds)} s` : seconds < 5400 ? `${Math.round(seconds / 60)} min` : `${german(seconds / 3600)} h`;
}

const german = (n: number, digits = 1) => n.toLocaleString('de-DE', { minimumFractionDigits: digits, maximumFractionDigits: digits });
const short = (n: number) => n.toLocaleString('de-DE', { maximumFractionDigits: 2 });

const weatherOf = (values: LivingValues, kind: Kind): Weather => scaleWeather(KINDS[kind], {
  clouds: Number(values.CloudBias), rain: Number(values.RainAmount), wind: Number(values.WindAmount), fog: Number(values.FogAmount), thunder: Number(values.ThunderAmount),
});

const skyOf = (values: LivingValues, latitude: number, hour = Number(values.StartHour)) => skyAtHour(Number(values.StartDay) || SAMPLE_DAY, hour, latitude);

/** Das Meer, wie es das Plugin mit diesen Werten rechnen würde. */
function seaOf(values: LivingValues, wind: number, fetch: number): Sea {
  const weather = values.bWindFromWeather === true;
  const from = weather ? WEATHER_FROM : Number(values.OwnWindFrom);
  return makeSea(weather ? wind : Number(values.OwnWindSpeed), ((from + 180) * Math.PI) / 180, fetch, Number(values.WaveScale), Number(values.FoamAmount));
}

/** Das Schiff im Wasser mit diesen Werten auf diesem Meer. */
function shipWaterOf(sea: Sea, values: LivingValues, speed: number, rain: number): ShipWater {
  return makeShipWater(knots(speed), tearing(sea.height, sea.wind, rain), {
    rise: Number(values.WakeStrength), depth: Number(values.WakeDepth), hullAmount: Number(values.ShipFoam),
    trailAmount: Number(values.TrailFoam), trailTime: Number(values.TrailTime), tearing: Number(values.FoamTearing),
  });
}

/** Befehle, mit denen sich dieselben Werte im laufenden Spiel ausprobieren lassen. */
function seaCommands(values: LivingValues): string[] {
  const start = defaultsOf(SEA);
  const lines: string[] = [];
  if (values.WaveScale !== start.WaveScale) lines.push(`${SEA.console}.WaveScale ${values.WaveScale}`);
  if (values.FoamAmount !== start.FoamAmount) lines.push(`${SEA.console}.Foam ${values.FoamAmount}`);
  if (!values.bWindFromWeather) lines.push(`${SEA.console}.Wind ${values.OwnWindSpeed} ${values.OwnWindFrom}`);
  return lines;
}

function shipWaterCommands(values: LivingValues): string[] {
  const start = defaultsOf(SHIP_WATER);
  const changed = (...ids: string[]) => ids.some((id) => values[id] !== start[id]);
  const lines: string[] = [];
  if (changed('WakeStrength', 'WakeDepth')) lines.push(`${SHIP_WATER.console}.Waves ${values.WakeStrength} ${values.WakeDepth}`);
  if (changed('ShipFoam')) lines.push(`${SHIP_WATER.console}.Foam ${values.ShipFoam}`);
  if (changed('TrailFoam', 'TrailTime', 'FoamTearing')) lines.push(`${SHIP_WATER.console}.Trail ${values.TrailFoam} ${values.TrailTime} ${values.FoamTearing}`);
  if (changed('bUseFluidNinja', 'SimulationStrength')) lines.push(`${SHIP_WATER.console}.Simulation ${values.bUseFluidNinja ? values.SimulationStrength : 0}`);
  return lines;
}

function bowWaveCommands(values: LivingValues): string[] {
  const start = defaultsOf(BOW_WAVE);
  const lines: string[] = [];
  const add = (command: string, ...ids: string[]) => { if (ids.some((id) => values[id] !== start[id])) lines.push(`${BOW_WAVE.console}.${command} ${ids.map((id) => values[id]).join(' ')}`); };
  add('Height', 'BowHeight');
  add('Foam', 'BowFoam');
  add('Spray', 'SprayAmount', 'SprayLifeSpan', 'SprayLingerTime');
  add('Limits', 'ImpactStrength', 'ImpactThreshold', 'ImpactCooldown');
  return lines;
}

/** Himmel, Wetter und Luft: jeder geänderte Wert mit `Set`, die Uhrzeit mit eigenem Befehl, weil sie sonst erst beim nächsten Start gilt. */
function setCommands(system: LivingSystem, values: LivingValues): string[] {
  const start = defaultsOf(system);
  return system.settings.filter((s) => s.id !== 'StartDay' && values[s.id] !== start[s.id])
    .map((s) => (s.id === 'StartHour' ? `${system.console}.Time ${values[s.id]}` : `${system.console}.Set ${s.id} ${values[s.id]}`));
}

/** Manche Werte wirken nur bei bestimmtem Wetter oder Licht. Passt das eingestellte nicht, zeigen die drei Bilder ein passendes. */
const FITTING: Record<string, { fits: (weather: Weather, test: Test, sunHeight: number) => boolean; test: Partial<Test>; note: string }> = {
  FoamTearing: { fits: (w) => w.wind >= 11, test: { kind: 'Rain', fetch: 300 }, note: 'Die Bilder zeigen es bei Regenwetter auf offener See, bei deinem Testwetter ist das Meer dafür zu ruhig.' },
  NightLight: { fits: (_w, _t, sun) => sun < -12, test: { hour: 23 }, note: 'Die Bilder zeigen 23 Uhr, bei deiner Uhrzeit ist es dafür zu hell.' },
  StartDay: { fits: () => false, test: { hour: 19 }, note: 'Die Bilder zeigen immer 19 Uhr. Bei 0 nimmt das Spiel das heutige Datum, die Vorschau dafür den 1. Mai.' },
  RainAmount: { fits: (w) => Math.max(w.rain, w.snow) > 0.3, test: { kind: 'Rain' }, note: 'Die Bilder zeigen es bei Regen, dein Testwetter bringt keinen.' },
  CloudBias: { fits: (w) => w.clouds > 0.3 && w.clouds < 0.7 && w.fog < 0.1, test: { kind: 'Cloudy' }, note: 'Die Bilder zeigen es bei wolkigem Wetter, da ist der Unterschied am größten.' },
  FogAmount: { fits: (w) => w.fog > 0.3, test: { kind: 'Fog' }, note: 'Die Bilder zeigen es bei Nebel, dein Testwetter bringt keinen.' },
  WindAmount: { fits: (w) => w.wind > 8 && w.fog < 0.1, test: { kind: 'Cloudy' }, note: 'Die Bilder zeigen es bei wolkigem Wetter, dein Testwetter bringt zu wenig Wind.' },
  SeaMist: { fits: (w, t) => mistOf(skyAtHour(SAMPLE_DAY, t.hour, t.latitude), w) > 0.4, test: { kind: 'Clear', hour: 5.5 }, note: 'Die Bilder zeigen einen ruhigen Morgen, bei deinem Testwetter gibt es kaum Schwaden.' },
  WindowLight: { fits: (_w, _t, sun) => sun < -4, test: { hour: 21 }, note: 'Die Bilder zeigen 21 Uhr, bei deiner Uhrzeit ist es dafür zu hell.' },
  AutumnColors: { fits: (_w, t) => t.autumn > 0, test: { autumn: 1 }, note: 'Die Bilder zeigen Ende Oktober.' },
  PodSize: { fits: (_w, t) => !t.whale, test: { whale: false }, note: 'Die Bilder zeigen Delfine. Wale kommen immer allein.' },
  BirdAmount: { fits: (w) => w.wind <= 21, test: { kind: 'Fair' }, note: 'Die Bilder zeigen heiteres Wetter, bei Sturm kommen keine Vögel.' },
  GradingStrength: { fits: (w, t) => w.clouds > 0.8 || t.hour !== 12, test: { kind: 'Storm' }, note: 'Die Bilder zeigen Sturm. An einem hellen Mittag ist der Unterschied klein.' },
};
/** Blick, in dem ein Wert am besten zu sehen ist. Beim Schiff eine Nummer aus `VIEWS`. */
const BEST: Record<string, number> = { WakeStrength: 0, WakeDepth: 2, ShipFoam: 1, TrailFoam: 3, TrailTime: 3, FoamTearing: 3 };

const BEST_VIEW: Record<string, View> = { NightLight: NEAR, StartHour: skyView(116), StartDay: skyView(275), WindAmount: NEAR, SeaMist: NEAR, GradingStrength: NEAR, TownSize: OVER_TOWN, MostBoats: { ...AT_SHORE, up: 40, aim: 30, moved: [110, 230] }, WindowLight: AT_SHORE, BirdAmount: IN_FLOCK, PodSize: BESIDE };

/** Kurzes Leuchten in den Wolken. Die Abstände sind gestreut wie im Plugin, das Licht bleibt gedämpft und flackert nicht. */
function flashAt(thunder: number, clock: number): number {
  if (thunder <= 0.08) return 0;
  const pause = 9.5 / Math.max(thunder, 0.2);
  const turn = Math.floor(clock / pause);
  const since = clock - (turn + 0.15 + 0.6 * Math.abs(Math.sin(turn * 12.9898) % 1)) * pause;
  return since < 0 || since > 1.2 ? 0 : 0.8 * Math.exp(-since * 4);
}

const wantsStill = () => window.matchMedia('(prefers-reduced-motion: reduce)').matches;

/** Schiff auf der eingestellten See. */
function Stage({ shown, onFail }: { shown: Shown; onFail: () => void }) {
  const holder = useRef<HTMLDivElement>(null);
  const now = useRef(shown);
  const dirty = useRef(true);
  now.current = shown;
  useEffect(() => { dirty.current = true; }, [shown]);

  useEffect(() => {
    const box = holder.current!;
    const canvas = document.createElement('canvas');
    canvas.setAttribute('role', 'img');
    canvas.setAttribute('aria-label', 'Schiff von 30 Metern Länge auf der eingestellten See');
    let scene: SeaScene;
    try {
      scene = new SeaScene(canvas);
    } catch {
      onFail();
      return;
    }
    box.append(canvas);
    const still = wantsStill();
    let sharp = Math.min(1.5, window.devicePixelRatio || 1);
    let clock = 12;
    let since = 0;
    let seen: Shown | null = null;
    let last = 0;
    let pace = 16;
    let request = 0;
    const frame = (time: number) => {
      request = requestAnimationFrame(frame);
      const step = last ? time - last : 16;
      last = time;
      const width = Math.round(box.clientWidth * sharp);
      const height = Math.round(box.clientHeight * sharp);
      if (!width || !height || (still && !dirty.current && canvas.width === width && canvas.height === height)) return;
      if (!still) clock += Math.min(step, 60) / 1000;
      // Schwache Grafikkarten bekommen ein gröberes Bild statt eines ruckelnden
      pace = pace * 0.95 + step * 0.05;
      if (pace > 40 && sharp > 0.5) {
        sharp = Math.max(0.5, sharp * 0.8);
        pace = 16;
      }
      const { sea, air, view, water, later, solids, moving } = now.current;
      // Mit jeder Einstellung beginnt die Uhr wieder von vorn
      if (seen !== now.current) since = 0;
      else if (!still) since += Math.min(step, 60) / 1000;
      seen = now.current;
      scene.draw(sea, later && since > 0 ? later(since) : air, clock, width, height, view, water, still ? 0 : flashAt(air.weather.thunder, clock), solids, moving?.(clock));
      dirty.current = false;
    };
    request = requestAnimationFrame(frame);
    return () => {
      cancelAnimationFrame(request);
      scene.dispose();
      canvas.remove();
    };
  }, [onFail]);

  return <div className="living-view" ref={holder} />;
}

const SIDE_VIEW = [[-15, -1], [-15, 2], [-11, 2], [-11, 4.4], [-7, 4.4], [-7, 6.7], [-4.4, 6.7], [-4.4, 11], [-4, 11], [-4, 6.7], [-1.2, 6.7], [-1.2, 2], [2, 2], [15, 3.5], [12, -1.6], [-13, -1.6]] as const;

/** Wasser neben dem Rumpf ohne die Wellen des Meers, Höhen doppelt so groß gezeichnet wie Längen. Gestrichelt mit Standardwerten. */
function WakeProfile({ water }: { water: ShipWater }) {
  const start = defaultsOf(SHIP_WATER);
  const plain = { ...water, rise: Number(start.WakeStrength), depth: Number(start.WakeDepth) };
  const up = 2;
  const high = 3.6 * up;
  const low = 2.4 * up;
  const line = (w: ShipWater) => Array.from({ length: 134 }, (_, i) => -45 + i * 0.5).map((x) => `${x.toFixed(1)},${(-besideHull(w, x) * up).toFixed(3)}`).join(' ');
  const same = plain.rise === water.rise && plain.depth === water.depth;
  return (
    <figure className="living-wake">
      <svg viewBox={`-49 ${-high} 71 ${high + low}`} role="img" aria-label="Wasser neben dem Rumpf mit Höhenskala in Metern">
        {[-2, -1, 0, 1, 2, 3].map((m) => <g key={m}><line className="living-grid" x1="-45" x2="22" y1={-m * up} y2={-m * up} /><text x="-45.6" y={-m * up + 0.35}>{m} m</text></g>)}
        <polygon className="living-hull" points={SIDE_VIEW.map(([x, y]) => `${x},${-y * up}`).join(' ')} />
        <polygon className="living-water" points={`-45,${low} ${line(water)} 21.5,${low}`} />
        <polyline className="living-line" points={line(water)} />
        {!same && <polyline className="living-line living-plain" points={line(plain)} />}
      </svg>
      <figcaption className="muted">So steht das Wasser neben dem Rumpf, der Bug zeigt nach rechts. Höhen sind doppelt so groß gezeichnet wie Längen.{same ? '' : ' Gestrichelt: Standard.'}</figcaption>
    </figure>
  );
}

/** Schnitt durch die Wellen entlang des Schiffs, gestrichelt dieselben Wellen mit Standardwerten. */
function Profile({ sea, plain }: { sea: Sea; plain: Sea }) {
  const canvas = useRef<HTMLCanvasElement>(null);
  const now = useRef({ sea, plain });
  now.current = { sea, plain };

  useEffect(() => {
    const el = canvas.current!;
    const pen = el.getContext('2d')!;
    const style = getComputedStyle(el);
    const color = (name: string) => style.getPropertyValue(name).trim();
    const [text, muted, line, water, mark] = ['--text', '--muted', '--line', '--accent', '--warn'].map(color) as [string, string, string, string, string];
    const still = wantsStill();
    const start = performance.now();
    let request = 0;
    const frame = (time: number) => {
      request = requestAnimationFrame(frame);
      const { sea: s, plain: p } = now.current;
      const width = el.clientWidth;
      const height = el.clientHeight;
      const sharp = Math.min(2, window.devicePixelRatio || 1);
      if (!width) return;
      el.width = Math.round(width * sharp);
      el.height = Math.round(height * sharp);
      pen.setTransform(sharp, 0, 0, sharp, 0, 0);
      const clock = still ? 12 : 12 + (time - start) / 1000;
      const left = 44;
      const meters = width < 500 ? 90 : 170;
      const across = (width - left) / meters;
      const up = Math.min(across, (height / 2 - 6) / Math.max(5, s.height, p.height));
      const zero = height * 0.54;
      pen.font = '12px system-ui, sans-serif';
      pen.textBaseline = 'middle';
      pen.textAlign = 'right';
      pen.lineWidth = 1;
      const most = Math.floor((height * 0.46 - 8) / up);
      const step = most >= 10 ? 5 : most >= 4 ? 2 : 1;
      for (let m = -Math.floor(most / step) * step; m <= most; m += step) {
        pen.strokeStyle = line;
        pen.beginPath();
        pen.moveTo(left, zero - m * up);
        pen.lineTo(width, zero - m * up);
        pen.stroke();
        pen.fillStyle = muted;
        pen.fillText(`${m} m`, left - 8, zero - m * up);
      }
      const surface = (from: Sea) => {
        pen.beginPath();
        for (let x = left; x <= width; x += 3) {
          const along = (x - left) / across - meters / 2;
          pen.lineTo(x, zero - levelAt(from, Math.cos(COURSE) * along, Math.sin(COURSE) * along, clock) * up);
        }
      };
      const ride = rideOf(s, clock);
      pen.save();
      pen.translate(left + (meters / 2) * across, zero - ride.height * up);
      pen.rotate(-Math.atan2(ride.pitch * up, across));
      pen.scale(across, -up);
      pen.fillStyle = text;
      pen.beginPath();
      for (const [x, y] of SIDE_VIEW) pen.lineTo(x, y);
      pen.fill();
      pen.restore();
      surface(s);
      pen.lineTo(width, height);
      pen.lineTo(left, height);
      pen.closePath();
      pen.globalAlpha = 0.35;
      pen.fillStyle = water;
      pen.fill();
      pen.globalAlpha = 1;
      surface(s);
      pen.strokeStyle = water;
      pen.lineWidth = 2.5;
      pen.stroke();
      if (Math.abs(s.height - p.height) > 0.01) {
        pen.setLineDash([5, 5]);
        surface(p);
        pen.strokeStyle = mark;
        pen.lineWidth = 1.5;
        pen.stroke();
        pen.setLineDash([]);
        pen.fillStyle = mark;
        pen.fillText('gestrichelt: Standard', width - 4, 10);
      }
    };
    request = requestAnimationFrame(frame);
    return () => cancelAnimationFrame(request);
  }, []);

  return <canvas className="living-profile" ref={canvas} role="img" aria-label="Schnitt durch die Wellen mit Schiff und Höhenskala" />;
}

/** Karte oder Zeitstrahl für Werte, die vom Schiff aus kaum zu sehen sind. */
function sketchFor(id: string, value: number, values: LivingValues): ((pen: CanvasRenderingContext2D, width: number, height: number) => void) | undefined {
  const now = { ...values, [id]: value };
  const map = (v: MapValues) => (pen: CanvasRenderingContext2D, width: number, height: number) => drawMap(pen, width, height, v);
  switch (id) {
    case 'TownRange':
    case 'HamletAmount': return map({ whole: id === 'HamletAmount', show: 'towns', range: Number(now.TownRange), hamlets: Number(now.HamletAmount) });
    case 'HarbourDepth': return (pen, width, height) => drawHarbourDepth(pen, width, height, value);
    case 'ForestRange': return map({ show: 'forest', range: value });
    case 'GrassRange': return map({ show: 'grass', range: value / 1000 });
    case 'VisitRate':
    case 'WhaleShare': return (pen, width, height) => drawVisits(pen, width, height, Number(now.VisitRate), Number(now.WhaleShare));
    default: return undefined;
  }
}
const SKETCH_NOTE: Record<string, string> = {
  TownRange: 'Karte von oben: Quadrate sind echte Orte, Punkte Dörfer. Was außerhalb des Kreises liegt, steht noch nicht.',
  HamletAmount: 'Karte von oben: Quadrate sind echte Orte, Punkte Dörfer.',
  HarbourDepth: 'Schnitt vom Kai aufs Meer, an einem flachen Strand. Das Beispielschiff ist 18 m breit und reicht 8,5 m ins Wasser. In Unreal wird das Becken von selbst tiefer, wenn das eigene Schiff mehr braucht.',
  ForestRange: 'Karte von oben: dunkel einzelne Bäume mit Wind, heller einfachere Bäume, ganz hell Haine aus einem Modell.',
  GrassRange: 'Karte von oben, das Schiff liegt 200 m vor dem Ufer.',
  VisitRate: 'Beispiel für 20 Minuten an einer Küste bei ruhigem Wetter. Im Spiel fällt es jedes Mal anders aus.',
  WhaleShare: 'Beispiel für 20 Minuten auf offener See. Im Spiel fällt es jedes Mal anders aus.',
};

/** Die Zeichnung zum eingestellten Wert, unter den drei Bildern. */
function Sketch({ id, value, values }: { id: string; value: number; values: LivingValues }) {
  const canvas = useRef<HTMLCanvasElement>(null);
  useEffect(() => {
    const el = canvas.current!;
    el.width = 1440;
    el.height = 540;
    sketchFor(id, value, values)?.(el.getContext('2d')!, el.width, el.height);
  }, [id, value, values]);
  return (
    <figure className="living-wake">
      <canvas className="living-sketch" ref={canvas} role="img" aria-label="Zeichnung zum eingestellten Wert" />
      <figcaption className="muted">{SKETCH_NOTE[id]}</figcaption>
    </figure>
  );
}

/** Drei Bilder je Wert: niedrig, mittel, hoch. Alles andere bleibt, wie es eingestellt ist. `key` ändert sich mit jeder Einstellung. */
function useLooks(system: LivingSystem, key: string, picture: (setting: LivingSetting, value: number) => Shown, values: LivingValues, enabled: boolean): Record<string, string> {
  const [pictures, setPictures] = useState<Record<string, string>>({});
  const scene = useRef<{ canvas: HTMLCanvasElement; scene: SeaScene } | null>(null);
  const now = useRef(picture);
  now.current = picture;
  useEffect(() => () => {
    scene.current?.scene.dispose();
    scene.current = null;
  }, []);
  useEffect(() => {
    if (!enabled) return;
    // Erst wenn der Regler kurz stillsteht
    const timer = setTimeout(() => {
      try {
        if (!scene.current) {
          const canvas = document.createElement('canvas');
          scene.current = { canvas, scene: new SeaScene(canvas) };
        }
        const next: Record<string, string> = {};
        const sketchOf = (id: string, value: number): string | undefined => {
          const draw = sketchFor(id, value, values);
          if (!draw) return undefined;
          const canvas = document.createElement('canvas');
          canvas.width = 480;
          canvas.height = 270;
          draw(canvas.getContext('2d')!, 480, 270);
          return canvas.toDataURL('image/png');
        };
        for (const s of system.settings) {
          for (const look of s.looks ?? []) {
            const drawn = sketchOf(s.id, look.value);
            if (drawn) {
              next[`${s.id}:${look.value}`] = drawn;
              continue;
            }
            const shown = now.current(s, look.value);
            scene.current.scene.draw(shown.sea, shown.air, 12, 480, 270, shown.view, shown.water, 0, shown.solids, shown.moving?.(12));
            next[`${s.id}:${look.value}`] = scene.current.canvas.toDataURL('image/jpeg', 0.85);
          }
        }
        setPictures(next);
      } catch { /* ohne Grafikkarte bleiben die Texte */ }
    }, 250);
    return () => clearTimeout(timer);
  }, [system, key, enabled]);
  return pictures;
}

function Setting({ setting, value, hints, pictures, onChange, children }: { setting: LivingSetting; value: number | boolean; hints: string[]; pictures: Record<string, string>; onChange: (v: number | boolean) => void; children?: React.ReactNode }) {
  const id = `living-${setting.id}`;
  return (
    <section className="living-setting">
      <div className="living-setting-head">
        <h3><label htmlFor={id}>{setting.label}</label></h3>
        <code>{setting.id}</code>
        <output htmlFor={id}>{typeof value === 'boolean' ? (value ? 'an' : 'aus') : `${german(value, (setting.step ?? 1) >= 1 ? 0 : setting.step === 0.5 ? 1 : 2)}${setting.unit ? ` ${setting.unit}` : ''}`}</output>
      </div>
      <p>{setting.text}</p>
      {typeof value === 'boolean'
        ? <input id={id} type="checkbox" checked={value} onChange={(e) => onChange(e.target.checked)} />
        : <input id={id} type="range" min={setting.min} max={setting.max} step={setting.step} value={value} onChange={(e) => onChange(Number(e.target.value))} />}
      {hints.map((h) => <p key={h} className="living-hint" role="status">{h}</p>)}
      {setting.looks && (
        <div className="living-looks">
          {setting.looks.map((l) => (
            <button key={l.value} aria-pressed={value === l.value} onClick={() => onChange(l.value)}>
              {pictures[`${setting.id}:${l.value}`] ? <img src={pictures[`${setting.id}:${l.value}`]} alt="" /> : <span className="living-blank" />}
              <strong>{l.name}: {short(l.value)}{setting.unit ? ` ${setting.unit}` : ''}</strong>
              <span className="muted">{l.text}</span>
            </button>
          ))}
        </div>
      )}
      {setting.unseen && <p className="muted">{setting.unseen}</p>}
      {children}
      <div className="living-effects">
        <div><strong>Ändert sich mit</strong><ul>{setting.changes.map((c) => <li key={c}>{c}</li>)}</ul></div>
        <div><strong>Bleibt gleich</strong><ul>{setting.same.map((c) => <li key={c}>{c}</li>)}</ul></div>
      </div>
    </section>
  );
}

type SystemId = 'sky' | 'weather' | 'air' | 'sea' | 'shipWater' | 'bowWave' | 'towns' | 'forests' | 'animals';
const SYSTEMS: { id: SystemId; system: LivingSystem; note: string }[] = [
  { id: 'sky', system: SKY, note: 'Sonne, Mond und Uhrzeit kommen aus denselben Formeln wie im Plugin. Die Farben des Himmels und die Sterne sind vereinfacht.' },
  { id: 'weather', system: WEATHER, note: 'Die Zahlen des Wetters sind dieselben wie bei bcs.Weather.Kind im Spiel. Wie Wolken und Regen aussehen, ist vereinfacht, in Unreal sind die Wolken räumlich.' },
  { id: 'air', system: AIR, note: 'Sichtweite, Schwaden und Farbstimmung rechnen wie im Plugin, hier für die Atlantikküste. Zum Abschätzen: Die Seezeichen stehen 60 bis 900 m hinter dem Schiff, die Küste 2 km und die Berge 8 km entfernt.' },
  { id: 'sea', system: SEA, note: 'Die Wellen kommen aus denselben Formeln wie im Plugin, auch die Höhen in Metern. Licht, Wasserfarbe, Schaummuster und Schiff sind vereinfacht. Regen, Nebel und Brandung lässt die Vorschau hier weg, damit das Wasser zu sehen ist.' },
  { id: 'shipWater', system: SHIP_WATER, note: 'Das Schiff ist 30 m lang und fährt geradeaus auf dem Meer, das du unter „Meer“ einstellst. Schiffswellen und Alter des Schaums kommen aus denselben Formeln wie im Plugin. Schaummuster und Licht sind vereinfacht.' },
  { id: 'bowWave', system: BOW_WAVE, note: 'Wasserband und Gischt sind nur in Unreal zu sehen. Hier fehlen sie im Bild, die Höhe des Kamms ist aber gerechnet wie im Plugin: für dieses Schiff bei ruhigem Wasser.' },
  { id: 'towns', system: TOWNS, note: 'Den Ort hat der Planer des Plugins gesetzt, ein Hafen in Nordeuropa mit 20.000 Einwohnern. Die Vorschau kennt ihn in sieben Größen und nimmt die nächste. Häuser, Kräne und Land sind vereinfacht, in Unreal bestehen sie aus einzelnen Teilen.' },
  { id: 'forests', system: FORESTS, note: 'Der Wald folgt denselben Regeln wie im Plugin: feste Plätze, feste Zufallszahlen, Haine und Lichtungen. Die Bäume sind vereinfacht, in Unreal sind es ganze Modelle mit Blättern und Wind.' },
  { id: 'animals', system: ANIMALS, note: 'Anzahl, Bahnen, Sprünge und Pausen sind wie im Plugin. Die Körper sind vereinfacht. Vögel und Delfine sind hier etwas größer, und auf den kleinen Bildern springen alle Delfine zugleich, damit man sie zählen kann.' },
];

const TEST: Test = { kind: 'Clear', fetch: 30, knots: 0, view: 0, hour: 12, latitude: 54, autumn: 0, whale: false };
/** Werte bleiben, wenn man die Ansicht wechselt. */
const kept = {
  open: 'sky' as SystemId,
  values: Object.fromEntries(SYSTEMS.map((s) => [s.id, defaultsOf(s.system)])) as Record<SystemId, LivingValues>,
  test: {
    sky: { ...TEST, kind: 'Fair' }, weather: { ...TEST, kind: 'Cloudy' }, air: { ...TEST, kind: 'Cloudy' },
    sea: { ...TEST, kind: 'Storm', fetch: 300 }, shipWater: { ...TEST, knots: 20, view: 1 },
    bowWave: { ...TEST, kind: 'Cloudy', fetch: 300, knots: 20 },
    towns: { ...TEST, kind: 'Fair' }, forests: { ...TEST, kind: 'Fair' }, animals: { ...TEST, kind: 'Fair' },
  } as Record<SystemId, Test>,
};

/** Lebendige Welt: Was verändert welcher Wert? Jedes System hat eine eigene Datei unter Resources/settings. */
export function LivingWorldView() {
  const { dispatch } = useStudio();
  const [open, setOpen] = useState(kept.open);
  const [all, setAll] = useState(kept.values);
  const [tests, setTests] = useState(kept.test);
  const [flat, setFlat] = useState(false);
  const fail = useRef(() => setFlat(true)).current;
  kept.open = open;
  kept.values = all;
  kept.test = tests;

  const { system, note } = SYSTEMS.find((s) => s.id === open)!;
  const atShip = open === 'shipWater' || open === 'bowWave';
  const onWater = open === 'sea' || atShip;
  const onLand = open === 'towns' || open === 'forests';
  const values = all[open];
  const test = tests[open];
  const setTest = (next: Partial<Test>) => setTests((old) => ({ ...old, [open]: { ...old[open], ...next } }));
  const change = (id: string, v: number | boolean) => setAll((old) => ({ ...old, [open]: { ...old[open], [id]: v } }));

  /** Die Welt, wenn im offenen System diese Werte gelten. Alle anderen Systeme behalten, was unter ihrem Namen eingestellt ist. */
  const shownWith = (now: LivingValues, view: View, at = test): Shown => {
    const set = { ...all, [open]: now };
    const weather = weatherOf(set.weather, at.kind);
    const sea = seaOf(set.sea, weather.wind, at.fetch);
    if (onWater) {
      const air = makeAir(skyAtHour(SAMPLE_DAY, 12, 54), { ...weather, rain: 0, snow: 0, fog: 0, thunder: 0 }, { ...PLAIN_AIR, grading: 0 });
      if (open === 'sea') return { sea, air, view };
      return { sea: underway(sea, knots(at.knots), COURSE), air, view, water: shipWaterOf(sea, set.shipWater, at.knots, weather.rain) };
    }
    const look = { nightLight: Number(set.sky.NightLight), sight: Number(set.air.SightRange), mist: Number(set.air.SeaMist), grading: Number(set.air.GradingStrength), coast: true };
    if (onLand || open === 'animals') {
      const sky = skyAtHour(SAMPLE_DAY, at.hour, at.latitude);
      const air = makeAir(sky, weather, { ...look, coast: false });
      // Vor der Küste sind die Wellen kleiner
      const calm = seaOf(set.sea, Math.min(weather.wind, open === 'animals' ? 9 : 25), 30);
      if (open === 'animals') {
        const animals = { birds: weather.wind > 21 ? 0 : Number(now.BirdAmount), dolphins: Number(now.PodSize), whale: at.whale, leap: view === BESIDE };
        return { sea: calm, air, view, moving: (time) => animalMesh(animals, calm, time) };
      }
      const t = set.towns;
      const f = set.forests;
      const plan = planFor(Number(t.TownSize));
      const woods = { density: Number(f.PlantDensity), amount: Number(f.ForestAmount), size: Number(f.TreeSize), grass: Number(f.GrassRange), autumn: at.autumn * Number(f.AutumnColors) };
      // Bei den Wäldern steht kein Ort im Weg
      const shownPlan = open === 'towns' ? plan : undefined;
      const solids = [remembered(JSON.stringify([shownPlan?.size, woods]), () => landMesh(shownPlan, woods))];
      const light = sky.sunHeight < 1.5 ? awake(Number(t.WindowLight), at.hour) : 0;
      if (shownPlan) solids.push(remembered(JSON.stringify(['town', shownPlan.size, light, t.MostBoats]), () => townMesh(shownPlan, light, Number(t.MostBoats))));
      return { sea: calm, air, view, solids };
    }
    if (open !== 'sky') return { sea, air: makeAir(skyAtHour(SAMPLE_DAY, at.hour, at.latitude), weather, look), view };
    const airAt = (hour: number) => makeAir(skyOf(now, at.latitude, hour), weather, look);
    const hour = Number(now.StartHour);
    return { sea, view, air: airAt(hour), later: (seconds) => airAt(hour + (seconds * Number(now.TimeSpeed)) / 3600) };
  };
  const weather = useMemo(() => weatherOf(all.weather, test.kind), [all, test]);
  const sky = useMemo(() => (open === 'sky' ? skyOf(values, test.latitude) : skyAtHour(SAMPLE_DAY, test.hour, test.latitude)), [open, values, test]);
  const mainView = atShip ? VIEWS[test.view]!.view : open === 'sea' ? NEAR : onLand ? TO_LAND : open === 'animals' ? AROUND : DIRECTIONS[test.view]!.view;
  const shown = useMemo(() => shownWith(values, mainView), [open, all, test]);
  const { sea, water } = shown;
  const plain = useMemo(() => seaOf(defaultsOf(SEA), weather.wind, test.fetch), [weather, test]);
  const fitting = (s: LivingSetting) => {
    const other = FITTING[s.id];
    return other && !other.fits(KINDS[test.kind], test, sky.sunHeight) ? other : undefined;
  };
  const pictures = useLooks(system, JSON.stringify([open, all, test]), (setting, value) => {
    const other = fitting(setting);
    const at = { ...test, ...other?.test };
    const now = { ...values, [setting.id]: value };
    // Die Uhrzeit ist beim Himmel selbst ein Wert
    if (open === 'sky' && other?.test.hour !== undefined) now.StartHour = other.test.hour;
    const view = atShip ? VIEWS[BEST[setting.id] ?? 0]!.view : BEST_VIEW[setting.id] ?? (open === 'sea' ? NEAR : onLand ? TO_LAND : open === 'animals' ? AROUND : skyView(115));
    return shownWith(now, view, at);
  }, values, !flat);

  const numbers: Record<string, number> = {
    Wind: sea.wind, Speed: knots(test.knots), Rough: water?.rough ?? 0, Waves: sea.height, Ninja: 1, NinjaRain: 1, SunHeight: sky.sunHeight,
    Wet: Math.max(KINDS[test.kind].rain, KINDS[test.kind].snow), Misty: KINDS[test.kind].fog, Stormy: KINDS[test.kind].thunder, Mist: mistOf(sky, weather),
    Ground: 1, Land: 1, Quality: 2, Autumn: test.autumn, Fetch: 300,
  };
  const commands = open === 'sea' ? seaCommands(values) : open === 'shipWater' ? shipWaterCommands(values) : open === 'bowWave' ? bowWaveCommands(values) : setCommands(system, values);
  const percent = (v: number) => `${Math.round(v * 100)} %`;
  const factsOf: Record<SystemId, () => [string, string][]> = {
    sky: () => [
      ['Sonne', `${Math.abs(Math.round(sky.sunHeight))}° ${sky.sunHeight < 0 ? 'unter dem Horizont' : 'hoch'}`],
      ['Mond', `${sky.moonHeight > 0 ? `${Math.round(sky.moonHeight)}° hoch` : 'nicht zu sehen'}, ${percent(sky.moonLight)} voll`],
      ['Ein Tag dauert', dayLasts(Number(values.TimeSpeed))],
    ],
    weather: () => [
      ['Wolken', percent(weather.clouds)],
      weather.snow > weather.rain ? ['Schnee', percent(weather.snow)] : ['Regen', percent(weather.rain)],
      ['Wind', `${german(weather.wind)} m/s`],
      ['Wellen', `${german(sea.height)} m`],
    ],
    air: () => {
      const sight = sightOf(sky, weather, Number(values.SightRange));
      const km = Math.min(sight.haze, sight.fog);
      return [
        ['Sicht', km < 1 ? `${Math.round(km * 100) * 10} m` : `${german(km, km < 10 ? 1 : 0)} km`],
        ['Schwaden', shown.air.mist > 0.02 ? percent(shown.air.mist) : 'keine'],
        ['Farben', `${percent(shown.air.saturation)} kräftig`],
      ];
    },
    sea: () => [
      ['Wellenhöhe', `${german(sea.height)} m`],
      ['mit Standard', `${german(plain.height)} m`],
      ['Wind am Wasser', `${german(sea.wind)} m/s`],
    ],
    shipWater: () => {
      const trail = water && water.speed > 1.2 && water.trailAmount > 0 ? trailLasts(water.trail) : 0;
      return [
        ['Bugwelle', `${german((water?.wake.high ?? 0) * (water?.rise ?? 0))} m`],
        ['Spur zu sehen', trail ? `${Math.round(trail)} s` : 'keine'],
        ['Länge der Spur', trail ? `${Math.round((trail * water!.speed) / 10) * 10} m` : 'keine'],
      ];
    },
    bowWave: () => [
      ['Kamm am Bug', `${german(previewCrest(knots(test.knots)) * Number(values.BowHeight))} m`],
      ['Tempo', `${test.knots} kn`],
      ['Wellenhöhe', `${german(sea.height)} m`],
    ],
    towns: () => {
      const people = PEOPLE * Number(values.TownSize);
      return [
        ['Einwohner', people.toLocaleString('de-DE')],
        ['Häuser etwa', String(planFor(Number(values.TownSize)).count)],
        ['Länge am Ufer', `${german(townLength(people) / 1000)} km`],
        ['Helle Fenster', sky.sunHeight < 1.5 ? percent(awake(Number(values.WindowLight), test.hour)) : 'keine, es ist Tag'],
      ];
    },
    forests: () => [
      ['Abstand im Wald', `${german(7.2 / Math.sqrt(Number(values.PlantDensity)))} m`],
      ['Einzelne Bäume bis', `${german(Number(values.ForestRange) * 0.36)} km`],
      ['Haine bis', `${german(Number(values.ForestRange), 0)} km`],
    ],
    animals: () => [
      ['Möwen im Schwarm', weather.wind > 21 ? 'keine, es stürmt' : String(flockSize(Number(values.BirdAmount)))],
      test.whale ? ['Wale', '1'] : ['Delfine', String(podSize(Number(values.PodSize)))],
      ['Nächste Vögel nach', values.bAnimalsVisit ? `${Math.round(50 / Number(values.VisitRate))} bis ${Math.round(140 / Number(values.VisitRate))} s` : 'nur auf Befehl'],
    ],
  };
  const facts = factsOf[open]();

  const show = (s: LivingSetting) => (
    <Setting key={`${open}.${s.id}`} setting={s} value={values[s.id]!} hints={activeHints(s, values, numbers)} pictures={pictures} onChange={(v) => change(s.id, v)}>
      {s.id === 'WaveScale' && <Profile sea={sea} plain={plain} />}
      {water && (s.id === 'WakeStrength' || s.id === 'WakeDepth') && <WakeProfile water={water} />}
      {SKETCH_NOTE[s.id] && <Sketch id={s.id} value={Number(values[s.id])} values={values} />}
      {fitting(s) && <p className="muted">{fitting(s)!.note}</p>}
    </Setting>
  );

  const choice = <T extends { name: string }>(title: string, items: T[], active: (i: T, at: number) => boolean, onPick: (i: T, at: number) => void, disabled = false) => (
    <div className="living-choice" role="group" aria-label={title}>
      <span className="muted">{title}</span>
      {items.map((i, at) => <button key={i.name} className="small" disabled={disabled} aria-pressed={active(i, at)} onClick={() => onPick(i, at)}>{i.name}</button>)}
    </div>
  );

  return (
    <div className="living">
      <div className="living-systems" role="group" aria-label="System">
        {SYSTEMS.map((s) => <button key={s.id} aria-pressed={s.id === open} onClick={() => setOpen(s.id)}>{s.system.label}</button>)}
      </div>
      <div className="living-stage">
        {flat ? <p className="living-flat">Hier geht kein 3D. Die Texte und Zahlen darunter stimmen trotzdem.</p> : <Stage shown={shown} onFail={fail} />}
        <dl className="living-facts">
          {facts.map(([name, value]) => <div key={name}><dt>{name}</dt><dd>{value}</dd></div>)}
        </dl>
      </div>
      <div className="living-body" key={open}>
        <div className="living-head">
          <div>
            <h2>{system.label}</h2>
            <p className="muted">{system.intro}</p>
          </div>
          <button className="ghost" onClick={() => setAll((old) => ({ ...old, [open]: defaultsOf(system) }))}>Auf Standard zurück</button>
        </div>
        <div className="living-test">
          {atShip && choice('Fahrt', SPEEDS, (s) => s.knots === test.knots, (s) => setTest({ knots: s.knots }))}
          {atShip && choice('Blick', VIEWS, (_v, at) => at === test.view, (_v, at) => setTest({ view: at }))}
          {choice('Testwetter', onWater ? WINDS : WEATHERS, (w) => w.kind === test.kind, (w) => setTest({ kind: w.kind }), onWater && !all.sea.bWindFromWeather)}
          {onWater && choice('Ort', PLACES, (p) => p.fetch === test.fetch, (p) => setTest({ fetch: p.fetch }))}
          {(open === 'weather' || open === 'air' || onLand || open === 'animals') && choice('Tageszeit', HOURS, (h) => h.hour === test.hour, (h) => setTest({ hour: h.hour }))}
          {open === 'sky' && choice('Ort', LATITUDES, (l) => l.latitude === test.latitude, (l) => setTest({ latitude: l.latitude }))}
          {open === 'forests' && choice('Jahreszeit', SEASONS, (s) => s.autumn === test.autumn, (s) => setTest({ autumn: s.autumn }))}
          {open === 'animals' && choice('Im Wasser', GUESTS, (g) => g.whale === test.whale, (g) => setTest({ whale: g.whale }))}
          {(open === 'sky' || open === 'weather' || open === 'air') && choice('Blick nach', DIRECTIONS, (_v, at) => at === test.view, (_v, at) => setTest({ view: at }))}
        </div>
        {system.settings.filter((s) => s.group === 'important').map(show)}
        <details className="living-details">
          <summary>Feinheiten</summary>
          {system.settings.filter((s) => s.group === 'details').map(show)}
        </details>
        <section className="living-setting">
          <h3>In Unreal übernehmen</h3>
          <p>Dauerhaft: <em>BcsLivingWorldActor</em> ins Level ziehen, Komponente <em>{system.actorName ?? 'Sea'}</em> wählen und die Werte eintragen. Zum Ausprobieren im laufenden Spiel reicht die Konsole.</p>
          {commands.length ? (
            <div className="living-commands">
              <pre>{commands.join('\n')}</pre>
              <button className="small" onClick={() => void navigator.clipboard.writeText(commands.join('\n')).then(
                () => dispatch({ type: 'toast', kind: 'info', text: 'Befehle kopiert.' }),
                () => dispatch({ type: 'toast', kind: 'error', text: 'Kopieren hat nicht geklappt. Markier die Befehle und kopier sie von Hand.' }),
              )}>Kopieren</button>
            </div>
          ) : <p className="muted">Alles steht auf Standard. Sobald du etwas änderst, stehen hier die Befehle.</p>}
        </section>
        <p className="muted living-note">{note}</p>
      </div>
    </div>
  );
}
