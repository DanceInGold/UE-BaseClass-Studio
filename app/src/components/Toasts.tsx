import { useEffect } from 'react';
import type { Toast } from '../state';

export function Toasts({ toasts, onDismiss }: { toasts: Toast[]; onDismiss: (id: number) => void }) {
  useEffect(() => {
    if (!toasts.length) return;
    const timers = toasts.map((t) => setTimeout(() => onDismiss(t.id), t.kind === 'error' ? 8000 : 5000));
    return () => timers.forEach(clearTimeout);
  }, [toasts, onDismiss]);
  return (
    <div className="toasts" role="status" aria-live="polite">
      {toasts.map((t) => (
        <div key={t.id} className={`toast toast-${t.kind}`}>
          <span>{t.text}</span>
          <button className="icon" onClick={() => onDismiss(t.id)} aria-label="Schließen">×</button>
        </div>
      ))}
    </div>
  );
}
