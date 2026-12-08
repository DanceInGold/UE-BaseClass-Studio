import { useMemo } from 'react';
import { tokenize } from '../highlight';

export function CodeView({ code }: { code: string }) {
  const tokens = useMemo(() => tokenize(code), [code]);
  const lines = useMemo(() => code.split('\n').length, [code]);
  return (
    <div className="code">
      <pre className="gutter" aria-hidden>{Array.from({ length: lines }, (_, i) => i + 1).join('\n')}</pre>
      <pre className="source">
        <code>
          {tokens.map((t, i) => (t.kind === 'plain' ? t.text : <span key={i} className={`tk-${t.kind}`}>{t.text}</span>))}
        </code>
      </pre>
    </div>
  );
}
