import { describe, expect, it } from 'vitest';
import { tokenize } from './highlight';

describe('Hervorhebung', () => {
  it('erkennt Makros, Typen, Strings und Kommentare', () => {
    const t = tokenize('UPROPERTY(EditAnywhere)\nFName Tag = TEXT("Enemy"); // Ziel');
    const kinds = Object.fromEntries(t.filter((x) => x.kind !== 'plain').map((x) => [x.text, x.kind]));
    expect(kinds.UPROPERTY).toBe('macro');
    expect(kinds.FName).toBe('type');
    expect(kinds['"Enemy"']).toBe('string');
    expect(kinds['// Ziel']).toBe('comment');
  });

  it('verliert keinen Text', () => {
    const code = '#pragma once\nclass A : public B\n{\n\tint32 X = 5;\n};\n';
    expect(tokenize(code).map((t) => t.text).join('')).toBe(code);
  });
});
