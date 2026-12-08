import { describe, expect, it } from 'vitest';
import { renderTemplate, TemplateError } from '../src/template.js';

describe('Platzhalter-Sprache', () => {
  it('setzt Werte ein', () => {
    expect(renderTemplate('{{Class}}::{{param.x}}', { Class: 'UFoo', param: { x: 5 } })).toBe('UFoo::5');
  });

  it('kennt if, else und unless', () => {
    const t = '{{#if a}}A{{else}}B{{/if}}-{{#unless a}}N{{/unless}}';
    expect(renderTemplate(t, { a: true })).toBe('A-');
    expect(renderTemplate(t, { a: false })).toBe('B-N');
  });

  it('wertet leere Listen als falsch', () => {
    expect(renderTemplate('{{#if l}}x{{/if}}{{#unless l}}leer{{/unless}}', { l: [] })).toBe('leer');
  });

  it('läuft über Listen und sieht den äußeren Kontext', () => {
    const t = '{{#each items}}{{Class}}.{{this.n}}{{#unless @last}},{{/unless}}{{/each}}';
    expect(renderTemplate(t, { Class: 'C', items: [{ n: 'a' }, { n: 'b' }] })).toBe('C.a,C.b');
  });

  it('verschachtelt Blöcke', () => {
    expect(renderTemplate('{{#if a}}{{#if b}}ab{{else}}a{{/if}}{{/if}}', { a: true, b: false })).toBe('a');
  });

  it('meldet unbekannte Platzhalter', () => {
    expect(() => renderTemplate('{{nope}}', {})).toThrow(TemplateError);
    expect(() => renderTemplate('{{#if has.x}}{{/if}}', { has: {} })).toThrow(/has\.x/);
  });

  it('meldet offene und falsch geschlossene Blöcke', () => {
    expect(() => renderTemplate('{{#if a}}x', { a: 1 })).toThrow(/nicht geschlossen/);
    expect(() => renderTemplate('{{#if a}}x{{/each}}', { a: 1 })).toThrow(/ohne passendes/);
    expect(() => renderTemplate('{{else}}', {})).toThrow(/außerhalb/);
  });

  it('lässt normalen C++-Code in Ruhe', () => {
    const code = 'if (A) { B(); }\nTArray<int32> X = { 1, 2 };';
    expect(renderTemplate(code, {})).toBe(code);
  });
});
