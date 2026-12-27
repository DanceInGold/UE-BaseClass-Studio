import { visits } from './animals';
import { hash, noise } from './land';
import { smooth } from './seaWaves';

/** Zeichnungen für Werte, die im Bild vom Schiff aus kaum zu sehen sind: Karten von oben und ein Zeitstrahl. */
type Pen = CanvasRenderingContext2D;

const WATER = '#2f6277';
const MEADOW = '#a3a870';
const INK = '#10212a';
const FONT = 'system-ui, sans-serif';

/** Ufer der Karte in km nördlich vom Schiff. */
const coast = (east: number) => 0.2 + 1.9 * Math.sin(east / 5.2 + 0.6) + 0.8 * Math.sin(east / 1.9 + 2) + east * 0.05;

export interface MapValues {
  /** Kreis um das Schiff in km und was darin steht. */
  range: number;
  show: 'towns' | 'forest' | 'grass';
  hamlets?: number;
  /** Alles steht schon, ohne Kreis. */
  whole?: boolean;
  forest?: number;
}

/** Karte mit dem Schiff in der Mitte unten, Norden ist oben. */
export function drawMap(pen: Pen, width: number, height: number, v: MapValues): void {
  // Breite des Ausschnitts in km
  const across = v.show === 'grass' ? 2.4 : 44;
  const zoom = width / across;
  const [cx, cy] = [width / 2, height * (v.show === 'grass' ? 0.86 : 0.72)];
  // Beim Gras liegt das Schiff dicht vor dem Ufer
  const shore = (east: number) => (v.show === 'grass' ? 0.2 + 0.09 * Math.sin(east / 0.6) + 0.02 * Math.sin(east * 9) : coast(east));
  const px = (km: number) => km * zoom;
  pen.fillStyle = WATER;
  pen.fillRect(0, 0, width, height);
  pen.beginPath();
  pen.moveTo(0, 0);
  for (let x = 0; x <= width; x += 2) pen.lineTo(x, cy - px(shore((x - cx) / zoom)));
  pen.lineTo(width, 0);
  pen.closePath();
  pen.fillStyle = MEADOW;
  pen.fill();
  pen.strokeStyle = '#e3d8b2';
  pen.lineWidth = Math.max(1.5, width / 320);
  pen.stroke();

  if (v.show === 'forest' || v.show === 'grass') {
    const step = width / 160;
    for (let y = 0; y < height; y += step) {
      for (let x = 0; x < width; x += step) {
        const [east, up] = [(x - cx) / zoom, (cy - y) / zoom];
        const inland = up - shore(east);
        const far = Math.hypot(east, up);
        if (inland < (v.show === 'grass' ? 0.01 : 0.15) || far > v.range) continue;
        if (v.show === 'grass') {
          if (hash(x / step, y / step, 2) < 0.62) {
            pen.fillStyle = '#5f8a2e';
            pen.fillRect(x, y, step * 0.6, step);
          }
          continue;
        }
        if (0.25 + 0.3 * smooth(0, 6, inland) + (noise(east * 0.9, up * 0.9, 77) - 0.5) * 1.1 < 0.33 + 0.25 * hash(x / step, y / step, 4)) continue;
        // Nah einzelne Bäume mit Wind, dann einfachere, dahinter ganze Haine
        pen.fillStyle = far < v.range * 0.12 ? '#0f3d1a' : far < v.range * 0.36 ? '#245c2c' : '#4b7a45';
        pen.fillRect(x, y, step, step);
      }
    }
  }
  if (v.show === 'towns') {
    const place = (east: number, size: number, hamlet: boolean) => {
      const [x, y] = [cx + px(east), cy - px(shore(east) + 0.35)];
      const built = v.whole || Math.hypot(east, shore(east)) < v.range;
      pen.globalAlpha = built ? 1 : 0.35;
      pen.fillStyle = built ? (hamlet ? '#fff3d6' : '#c8402c') : INK;
      pen.strokeStyle = INK;
      pen.lineWidth = 1;
      pen.beginPath();
      if (hamlet) pen.arc(x, y, size, 0, Math.PI * 2);
      else pen.rect(x - size, y - size, size * 2, size * 2);
      pen.fill();
      pen.stroke();
      pen.globalAlpha = 1;
    };
    const dot = width / 480;
    const real = [-17.5, -8.6, 1.6, 10.8, 19.5];
    // Dörfer im Raster von 6,4 km, dieselbe feste Zufallszahl entscheidet bei jedem Wert
    for (let cell = -4; cell < 5; cell++) {
      for (let row = 0; row < 2; row++) {
        const east = (cell + 0.2 + 0.6 * hash(cell, row, 502)) * 6.4;
        if (hash(cell, row, 501) < 0.65 * (v.hamlets ?? 1) && real.every((r) => Math.abs(r - east) > 0.9)) place(east, 4.5 * dot, true);
      }
    }
    real.forEach((east, i) => place(east, (i % 3 ? 5 : 7.5) * dot, false));
  }
  if (!v.whole) {
    pen.strokeStyle = '#ffffff';
    pen.setLineDash([width / 60, width / 90]);
    pen.lineWidth = Math.max(1.5, width / 300);
    pen.beginPath();
    pen.arc(cx, cy, px(v.range), 0, Math.PI * 2);
    pen.stroke();
    pen.setLineDash([]);
  }
  // Schiff
  const s = width / 60;
  pen.fillStyle = '#ffffff';
  pen.strokeStyle = INK;
  pen.lineWidth = 1.5;
  pen.beginPath();
  pen.moveTo(cx, cy - s);
  pen.quadraticCurveTo(cx + s * 0.6, cy - s * 0.2, cx + s * 0.45, cy + s);
  pen.lineTo(cx - s * 0.45, cy + s);
  pen.quadraticCurveTo(cx - s * 0.6, cy - s * 0.2, cx, cy - s);
  pen.fill();
  pen.stroke();
  // Maßstab
  const [bar, label] = v.show === 'grass' ? [0.5, '500 m'] : [10, '10 km'];
  pen.font = `600 ${Math.round(width / 30)}px ${FONT}`;
  pen.textAlign = 'left';
  pen.textBaseline = 'bottom';
  pen.fillStyle = '#ffffff';
  pen.fillRect(width * 0.03, height * 0.95, px(bar), Math.max(2, height / 110));
  pen.fillText(label, width * 0.03, height * 0.94);
}

const COLORS = { birds: '#e9eef0', dolphins: '#6fc3dc', whale: '#f0b44c' };
/** Wer in den nächsten 20 Minuten da ist: oben Vögel, darunter Delfine und Wale. */
export function drawVisits(pen: Pen, width: number, height: number, rate: number, whales: number): void {
  pen.fillStyle = '#17323d';
  pen.fillRect(0, 0, width, height);
  const [left, right] = [width * 0.04, width * 0.96];
  const x = (seconds: number) => left + ((right - left) * seconds) / 1200;
  const size = Math.round(width / 28);
  const rows = { birds: height * 0.2, dolphins: height * 0.58, whale: height * 0.58 };
  pen.font = `600 ${size}px ${FONT}`;
  pen.textBaseline = 'alphabetic';
  pen.textAlign = 'left';
  pen.fillStyle = COLORS.birds;
  pen.fillText('Vögel', left, rows.birds - size * 0.4);
  pen.fillStyle = COLORS.dolphins;
  pen.fillText('Delfine', left, rows.dolphins - size * 0.4);
  pen.fillStyle = COLORS.whale;
  pen.fillText('Wale', left + size * 4.6, rows.dolphins - size * 0.4);
  const bar = height * 0.15;
  pen.fillStyle = 'rgba(255, 255, 255, 0.1)';
  for (const y of [rows.birds, rows.dolphins]) pen.fillRect(left, y, right - left, bar);
  for (const visit of visits(rate, whales)) {
    pen.fillStyle = COLORS[visit.kind];
    pen.fillRect(x(visit.from), rows[visit.kind], Math.max(2, x(visit.to) - x(visit.from) - 2), bar);
  }
  pen.fillStyle = '#dfe8ea';
  pen.font = `${Math.round(size * 0.85)}px ${FONT}`;
  for (const minute of [0, 5, 10, 15, 20]) {
    pen.textAlign = minute === 0 ? 'left' : minute === 20 ? 'right' : 'center';
    pen.fillText(minute === 20 ? '20 min' : String(minute), x(minute * 60), height * 0.93);
  }
}

/** Tiefe des Meeresbodens in m, so viele Meter vor dem Kai. Wie BcsTerrain::GroundAt an einem Strand und Dig im Becken davor. */
export function seabedAt(meters: number, harbourDepth: number): number {
  const shore = meters + 13;
  const beach = shore * 0.035 + 31.5 * (shore / 600) ** 2;
  return harbourDepth > 0 ? Math.max(beach, harbourDepth - Math.max(meters - 112, 0) / 2) : beach;
}

/** Schnitt vom Kai aufs Meer mit einem Schiff von 18 m Breite und 8,5 m Tiefgang. */
export function drawHarbourDepth(pen: Pen, width: number, height: number, depth: number): void {
  const zoom = width / 130;
  const quay = width * 0.16;
  const zero = height * 0.36;
  const size = Math.round(width / 30);
  const bottom = (x: number) => zero + seabedAt((x - quay) / zoom, depth) * zoom * 0.95;
  pen.fillStyle = '#cfe0e6';
  pen.fillRect(0, 0, width, height);
  pen.fillStyle = WATER;
  pen.fillRect(quay, zero, width - quay, height - zero);
  const draft = 8.5 * zoom * 0.95;
  const middle = quay + 12.5 * zoom;
  const half = 9 * zoom;
  // Ist es zu flach, liegt es höher als sonst auf dem Boden
  const missing = Math.max(8.5 - seabedAt(12.5, depth), 0) * zoom * 0.95;
  const aground = missing > 0;
  pen.save();
  pen.translate(0, -missing);
  pen.fillStyle = aground ? '#b3261e' : '#4a5a62';
  pen.beginPath();
  pen.moveTo(middle - half, zero - 6 * zoom);
  pen.lineTo(middle - half, zero + draft * 0.7);
  pen.lineTo(middle - half * 0.7, zero + draft);
  pen.lineTo(middle + half * 0.7, zero + draft);
  pen.lineTo(middle + half, zero + draft * 0.7);
  pen.lineTo(middle + half, zero - 6 * zoom);
  pen.closePath();
  pen.fill();
  pen.fillStyle = '#6d7b82';
  pen.fillRect(middle - half * 0.6, zero - 11 * zoom, half * 1.2, 5 * zoom);
  pen.restore();
  pen.beginPath();
  pen.moveTo(quay, height);
  for (let x = quay; x <= width; x += 2) pen.lineTo(x, bottom(x));
  pen.lineTo(width, height);
  pen.closePath();
  pen.fillStyle = '#c9b27c';
  pen.fill();
  pen.fillStyle = '#8d8f8c';
  pen.fillRect(0, zero - 3.2 * zoom, quay, height);
  pen.font = `600 ${size}px ${FONT}`;
  pen.textBaseline = 'middle';
  pen.textAlign = 'center';
  pen.fillStyle = '#1f2a2e';
  pen.fillText('Kai', quay / 2, zero + size);
  const x = width * 0.84;
  pen.strokeStyle = pen.fillStyle = '#ffffff';
  pen.lineWidth = Math.max(1.5, width / 400);
  pen.beginPath();
  pen.moveTo(x, zero);
  pen.lineTo(x, bottom(x));
  pen.stroke();
  pen.textAlign = 'left';
  const deep = seabedAt((x - quay) / zoom, depth);
  // Bei flachem Wasser passt die Zahl nicht hinein und steht darüber
  if (deep * zoom < size * 1.6) pen.fillStyle = '#1f2a2e';
  pen.fillText(`${deep.toFixed(0)} m`, x + size * 0.5, deep * zoom < size * 1.6 ? zero - size : zero + (bottom(x) - zero) / 2);
  pen.fillStyle = aground ? '#b3261e' : '#1f2a2e';
  pen.fillText(aground ? 'Schiff liegt auf Grund' : 'Schiff schwimmt', middle + half + size * 0.6, zero - 14 * zoom);
}
