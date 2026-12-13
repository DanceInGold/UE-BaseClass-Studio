// Prüft die Doku-Konvention für Presets (siehe CONTRIBUTING.md › Doku für Presets):
// pro Preset ein Ordner docs/presets/<id>/ mit README.md und details/, feste Abschnitte,
// jeder Baustein erwähnt, Übersicht verlinkt alles, relative Links in docs/ zeigen auf vorhandene Dateien.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');
const docsDir = path.join(root, 'docs');
const presetDocs = path.join(docsDir, 'presets');

const readJson = (file) => JSON.parse(fs.readFileSync(file, 'utf8'));
const presets = fs.readdirSync(path.join(root, 'presets', 'themes'))
  .filter((f) => f.endsWith('.preset.json'))
  .map((f) => readJson(path.join(root, 'presets', 'themes', f)));
const features = fs.readdirSync(path.join(root, 'presets', 'bausteine'))
  .filter((f) => f.endsWith('.baustein.json'))
  .map((f) => readJson(path.join(root, 'presets', 'bausteine', f)));

/** Abschnitte jeder Preset-Hauptseite, in dieser Reihenfolge. */
const SECTIONS = [
  'Was es macht',
  'So funktioniert es',
  'Kompatible Presets',
  'Bausteine',
  'Einstellungen',
  'Konsole und Debug',
  'Mehr dazu',
];

function listMarkdown(dir) {
  const out = [];
  for (const entry of fs.readdirSync(dir, { withFileTypes: true })) {
    const full = path.join(dir, entry.name);
    if (entry.isDirectory()) out.push(...listMarkdown(full));
    else if (entry.name.endsWith('.md')) out.push(full);
  }
  return out;
}

const rel = (file) => path.relative(root, file).split(path.sep).join('/');

test('jedes Preset hat einen Doku-Ordner mit README.md und details/', () => {
  for (const preset of presets) {
    const dir = path.join(presetDocs, preset.id);
    assert.ok(fs.existsSync(path.join(dir, 'README.md')), `docs/presets/${preset.id}/README.md fehlt (Vorlage: docs/presets/_vorlage/)`);
    const details = path.join(dir, 'details');
    assert.ok(fs.existsSync(details), `docs/presets/${preset.id}/details/ fehlt`);
    assert.ok(fs.readdirSync(details).some((f) => f.endsWith('.md')), `docs/presets/${preset.id}/details/ hat keine Seite`);
  }
});

test('kein Doku-Ordner ohne Preset (außer _gemeinsam, _vorlage)', () => {
  const ids = new Set(presets.map((p) => p.id));
  for (const entry of fs.readdirSync(presetDocs, { withFileTypes: true })) {
    if (!entry.isDirectory() || entry.name.startsWith('_')) continue;
    assert.ok(ids.has(entry.name), `docs/presets/${entry.name}/ gehört zu keinem Preset in presets/themes/`);
  }
});

test('Preset-Hauptseiten haben die festen Abschnitte in Reihenfolge', () => {
  for (const preset of presets) {
    const text = fs.readFileSync(path.join(presetDocs, preset.id, 'README.md'), 'utf8');
    const headings = [...text.matchAll(/^## (.+)$/gm)].map((m) => m[1].trim());
    const found = SECTIONS.map((s) => headings.indexOf(s));
    for (let i = 0; i < SECTIONS.length; i++) {
      assert.ok(found[i] >= 0, `docs/presets/${preset.id}/README.md: Abschnitt "## ${SECTIONS[i]}" fehlt`);
      if (i > 0) assert.ok(found[i] > found[i - 1], `docs/presets/${preset.id}/README.md: "## ${SECTIONS[i]}" steht vor "## ${SECTIONS[i - 1]}"`);
    }
    assert.match(text, /```mermaid/, `docs/presets/${preset.id}/README.md: kein Mermaid-Diagramm`);
    assert.match(text, new RegExp('`' + preset.id + '`'), `docs/presets/${preset.id}/README.md: Preset-ID \`${preset.id}\` fehlt im Steckbrief`);
  }
});

test('jeder Baustein eines Presets steht mit seiner ID auf dessen Seite', () => {
  for (const preset of presets) {
    const text = fs.readFileSync(path.join(presetDocs, preset.id, 'README.md'), 'utf8');
    for (const id of preset.funktionen) {
      assert.ok(text.includes('`' + id + '`'), `docs/presets/${preset.id}/README.md: Baustein \`${id}\` fehlt`);
    }
  }
});

test('Systembasis und allgemeine Bausteine stehen auf der gemeinsamen Seite', () => {
  const text = fs.readFileSync(path.join(presetDocs, '_gemeinsam', 'bausteine.md'), 'utf8');
  for (const f of features.filter((x) => x.gruppe === 'system' || x.gruppe === 'allgemein')) {
    assert.ok(text.includes('`' + f.id + '`'), `docs/presets/_gemeinsam/bausteine.md: Baustein \`${f.id}\` fehlt`);
  }
});

test('Übersicht verlinkt jedes Preset', () => {
  const text = fs.readFileSync(path.join(presetDocs, 'README.md'), 'utf8');
  for (const preset of presets) {
    assert.ok(text.includes(`](${preset.id}/README.md)`), `docs/presets/README.md: Link auf ${preset.id}/README.md fehlt`);
  }
});

test('relative Links in docs/ zeigen auf vorhandene Dateien', () => {
  const broken = [];
  for (const file of [...listMarkdown(docsDir), path.join(root, 'README.md'), path.join(root, 'CONTRIBUTING.md')]) {
    const text = fs.readFileSync(file, 'utf8').replace(/```[\s\S]*?```/g, '');
    for (const m of text.matchAll(/\]\(([^)\s]+)\)/g)) {
      const target = m[1];
      if (/^(https?:|mailto:|#)/.test(target) || target.includes('<')) continue; // Platzhalter in der Vorlage
      const filePart = decodeURI(target.split('#')[0]);
      if (!filePart) continue;
      if (!fs.existsSync(path.resolve(path.dirname(file), filePart))) broken.push(`${rel(file)} → ${target}`);
    }
  }
  assert.deepEqual(broken, []);
});
