/** Sehr kleiner C++-Hervorheber für die Vorschau. Liefert Tokens statt HTML, damit nichts escaped werden muss. */
export type TokenKind = 'comment' | 'string' | 'preproc' | 'macro' | 'keyword' | 'type' | 'number' | 'plain';
export interface Token {
  kind: TokenKind;
  text: string;
}

const KEYWORDS = new Set([
  'class', 'struct', 'enum', 'public', 'protected', 'private', 'virtual', 'override', 'const', 'return', 'if', 'else',
  'for', 'while', 'void', 'bool', 'float', 'double', 'int32', 'uint8', 'int64', 'true', 'false', 'nullptr', 'this',
  'static_cast', 'auto', 'break', 'typedef', 'static',
]);
const MACROS = /^(UCLASS|UPROPERTY|UFUNCTION|USTRUCT|UENUM|UMETA|GENERATED_BODY|DECLARE_\w+|DOREPLIFETIME|TEXT|UE_LOG|SCENE_QUERY_STAT|\w+_API)$/;

const RE = /(\/\/[^\n]*)|("(?:[^"\\\n]|\\.)*")|(^[ \t]*#[^\n]*)|(\b\d+(?:\.\d*)?f?\b)|(\b[A-Za-z_]\w*\b)|([\s\S])/gm;

export function tokenize(code: string): Token[] {
  const out: Token[] = [];
  const push = (kind: TokenKind, text: string): void => {
    const last = out[out.length - 1];
    if (last && last.kind === kind) last.text += text;
    else out.push({ kind, text });
  };
  for (const m of code.matchAll(RE)) {
    if (m[1]) push('comment', m[1]);
    else if (m[2]) push('string', m[2]);
    else if (m[3]) push('preproc', m[3]);
    else if (m[4]) push('number', m[4]);
    else if (m[5]) {
      const w = m[5];
      if (MACROS.test(w)) push('macro', w);
      else if (KEYWORDS.has(w)) push('keyword', w);
      else if (/^[AUFEIT][A-Z]\w*$/.test(w)) push('type', w);
      else push('plain', w);
    } else push('plain', m[6] ?? '');
  }
  return out;
}
