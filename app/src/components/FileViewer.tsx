import { useEffect, useState } from 'react';
import type { GeneratedFile } from '@bcs/core';
import { CodeView } from './CodeView';
import { copyText } from '../util';
import { useStudio } from '../context';

export function FileViewer({ files, compact = false }: { files: GeneratedFile[]; compact?: boolean }) {
  const { dispatch } = useStudio();
  const [path, setPath] = useState(files[0]?.path ?? '');
  useEffect(() => {
    if (!files.some((f) => f.path === path)) setPath(files[0]?.path ?? '');
  }, [files, path]);
  const file = files.find((f) => f.path === path) ?? files[0];
  if (!file) return <p className="muted">Keine Dateien.</p>;
  const label = (f: GeneratedFile) => (compact ? f.path.replace(/^Generated\//, '') : f.path);

  return (
    <div className={`viewer ${compact ? 'compact' : ''}`}>
      <div className="tabs" role="tablist">
        {files.map((f) => (
          <button key={f.path} role="tab" aria-selected={f.path === file.path} className={`tab ${f.path === file.path ? 'active' : ''}`} onClick={() => setPath(f.path)} title={f.owner === 'user' ? 'Gehört dir, wird nie überschrieben' : 'Gehört dem Tool, wird neu erzeugt'}>
            {label(f)}
            {f.owner === 'user' && <span className="own">deins</span>}
          </button>
        ))}
        <span className="spacer" />
        <button
          className="ghost small"
          onClick={async () => {
            const ok = await copyText(file.content);
            dispatch({ type: 'toast', kind: ok ? 'info' : 'error', text: ok ? `${file.path} kopiert.` : 'Kopieren hat der Browser nicht erlaubt.' });
          }}
        >
          Kopieren
        </button>
      </div>
      <CodeView code={file.content} />
    </div>
  );
}
