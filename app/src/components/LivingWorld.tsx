import { useEffect, useMemo, useRef, useState } from 'react';
import { useStudio } from '../context';
import { activeHints, defaultsOf, SEA, type LivingSetting, type LivingValues } from '../living/settings';
import { SeaScene } from '../living/seaScene';
import { COURSE, levelAt, makeSea, rideOf, type Sea } from '../living/seaWaves';

const WEATHERS = [
  { name: 'Klar', wind: 3.5 },
  { name: 'Wolkig', wind: 9 },
  { name: 'Regen', wind: 11 },
  { name: 'Sturm', wind: 25 },
];
const PLACES = [
  { name: 'Vor der Küste', fetch: 30 },
  { name: 'Offene See', fetch: 300 },
];
/** Richtung, aus der das Wetter der Vorschau weht. */
const WEATHER_FROM = 255;

interface Test {
  wind: number;
  fetch: number;
}

const german = (n: number, digits = 1) => n.toLocaleString('de-DE', { minimumFractionDigits: digits, maximumFractionDigits: digits });
const short = (n: number) => n.toLocaleString('de-DE', { maximumFractionDigits: 2 });

/** Das Meer, wie es das Plugin mit diesen Werten rechnen würde. */
function seaOf(values: LivingValues, test: Test): Sea {
  const weather = values.bWindFromWeather === true;
  const from = weather ? WEATHER_FROM : Number(values.OwnWindFrom);
  return makeSea(weather ? test.wind : Number(values.OwnWindSpeed), ((from + 180) * Math.PI) / 180, test.fetch, Number(values.WaveScale), Number(values.FoamAmount));
}

/** Befehle, mit denen sich dieselben Werte im laufenden Spiel ausprobieren lassen. */
function commandsOf(values: LivingValues): string[] {
  const start = defaultsOf(SEA);
  const lines: string[] = [];
  if (values.WaveScale !== start.WaveScale) lines.push(`${SEA.console}.WaveScale ${values.WaveScale}`);
  if (values.FoamAmount !== start.FoamAmount) lines.push(`${SEA.console}.Foam ${values.FoamAmount}`);
  if (!values.bWindFromWeather) lines.push(`${SEA.console}.Wind ${values.OwnWindSpeed} ${values.OwnWindFrom}`);
  return lines;
}

const wantsStill = () => window.matchMedia('(prefers-reduced-motion: reduce)').matches;

/** Schiff auf der eingestellten See. */
function Stage({ sea, onFail }: { sea: Sea; onFail: () => void }) {
  const holder = useRef<HTMLDivElement>(null);
  const now = useRef(sea);
  const dirty = useRef(true);
  now.current = sea;
  useEffect(() => { dirty.current = true; }, [sea]);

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
      scene.draw(now.current, clock, width, height);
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
      for (const [x, y] of [[-15, -1], [-15, 2], [-11, 2], [-11, 4.4], [-7, 4.4], [-7, 6.7], [-4.4, 6.7], [-4.4, 11], [-4, 11], [-4, 6.7], [-1.2, 6.7], [-1.2, 2], [2, 2], [15, 3.5], [12, -1.6], [-13, -1.6]] as const) pen.lineTo(x, y);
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

/** Drei Bilder je Wert: niedrig, mittel, hoch. Alles andere bleibt, wie es eingestellt ist. */
function useLooks(values: LivingValues, test: Test, enabled: boolean): Record<string, string> {
  const [pictures, setPictures] = useState<Record<string, string>>({});
  const scene = useRef<{ canvas: HTMLCanvasElement; scene: SeaScene } | null>(null);
  useEffect(() => () => {
    scene.current?.scene.dispose();
    scene.current = null;
  }, []);
  const key = JSON.stringify([values, test]);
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
        for (const s of SEA.settings) {
          for (const look of s.looks ?? []) {
            const shown: LivingValues = { ...values, [s.id]: look.value };
            // Der eigene Wind ist nur zu sehen, wenn er auch gilt
            if (s.id.startsWith('OwnWind')) shown.bWindFromWeather = false;
            scene.current.scene.draw(seaOf(shown, test), 12, 480, 270);
            next[`${s.id}:${look.value}`] = scene.current.canvas.toDataURL('image/jpeg', 0.85);
          }
        }
        setPictures(next);
      } catch { /* ohne Grafikkarte bleiben die Texte */ }
    }, 250);
    return () => clearTimeout(timer);
  }, [key, enabled]); // eslint-disable-line react-hooks/exhaustive-deps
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
      {children}
      <div className="living-effects">
        <div><strong>Ändert sich mit</strong><ul>{setting.changes.map((c) => <li key={c}>{c}</li>)}</ul></div>
        <div><strong>Bleibt gleich</strong><ul>{setting.same.map((c) => <li key={c}>{c}</li>)}</ul></div>
      </div>
    </section>
  );
}

/** Werte bleiben, wenn man die Ansicht wechselt. */
let lastValues = defaultsOf(SEA);
let lastTest: Test = { wind: 25, fetch: 300 };

/** Lebendige Welt: Was verändert welcher Wert? Bisher das Meer, die anderen Systeme folgen mit eigener Datei unter Resources/settings. */
export function LivingWorldView() {
  const { dispatch } = useStudio();
  const [values, setValues] = useState(lastValues);
  const [test, setTest] = useState(lastTest);
  const [flat, setFlat] = useState(false);
  const fail = useRef(() => setFlat(true)).current;
  lastValues = values;
  lastTest = test;

  const sea = useMemo(() => seaOf(values, test), [values, test]);
  const plain = useMemo(() => seaOf({ ...values, WaveScale: 1 }, test), [values, test]);
  const wanted = plain.height * Number(values.WaveScale);
  const numbers = { Wind: sea.wind, Reached: wanted > 0.01 ? sea.height / wanted : 1 };
  const pictures = useLooks(values, test, !flat);
  const commands = commandsOf(values);
  const change = (id: string, v: number | boolean) => setValues((old) => ({ ...old, [id]: v }));

  const show = (s: LivingSetting) => (
    <Setting key={s.id} setting={s} value={values[s.id]!} hints={activeHints(s, values, numbers)} pictures={pictures} onChange={(v) => change(s.id, v)}>
      {s.id === 'WaveScale' && <Profile sea={sea} plain={plain} />}
    </Setting>
  );

  const choice = <T extends { name: string }>(title: string, items: T[], active: (i: T) => boolean, onPick: (i: T) => void, disabled = false) => (
    <div className="living-choice" role="group" aria-label={title}>
      <span className="muted">{title}</span>
      {items.map((i) => <button key={i.name} className="small" disabled={disabled} aria-pressed={active(i)} onClick={() => onPick(i)}>{i.name}</button>)}
    </div>
  );

  return (
    <div className="living">
      <div className="living-stage">
        {flat ? <p className="living-flat">Hier geht kein 3D. Der Schnitt durch die Wellen darunter funktioniert trotzdem.</p> : <Stage sea={sea} onFail={fail} />}
        <dl className="living-facts">
          <div><dt>Wellenhöhe</dt><dd>{german(sea.height)} m</dd></div>
          <div><dt>mit Standard</dt><dd>{german(plain.height)} m</dd></div>
          <div><dt>Wind am Wasser</dt><dd>{german(sea.wind)} m/s</dd></div>
        </dl>
      </div>
      <div className="living-body">
        <div className="living-head">
          <div>
            <h2>{SEA.label}</h2>
            <p className="muted">{SEA.intro}</p>
          </div>
          <button className="ghost" onClick={() => setValues(defaultsOf(SEA))}>Auf Standard zurück</button>
        </div>
        <div className="living-test">
          {choice('Testwetter', WEATHERS, (w) => w.wind === test.wind, (w) => setTest({ ...test, wind: w.wind }), !values.bWindFromWeather)}
          {choice('Ort', PLACES, (p) => p.fetch === test.fetch, (p) => setTest({ ...test, fetch: p.fetch }))}
        </div>
        {SEA.settings.filter((s) => s.group === 'important').map(show)}
        <details className="living-details">
          <summary>Feinheiten</summary>
          {SEA.settings.filter((s) => s.group === 'details').map(show)}
        </details>
        <section className="living-setting">
          <h3>In Unreal übernehmen</h3>
          <p>Dauerhaft: <em>BcsLivingWorldActor</em> ins Level ziehen, Komponente <em>Sea</em> wählen und die Werte eintragen. Zum Ausprobieren im laufenden Spiel reicht die Konsole.</p>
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
        <p className="muted living-note">Die Wellen kommen aus denselben Formeln wie im Plugin, auch die Höhen in Metern. Licht, Wasserfarbe, Schaummuster und Schiff sind vereinfacht, und Brandung fehlt, weil hier keine Küste liegt.</p>
      </div>
    </div>
  );
}
