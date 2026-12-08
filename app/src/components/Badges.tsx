import type { Multiplayer } from '@bcs/core';

const MP: Record<Multiplayer['status'], { icon: string; label: string }> = {
  ja: { icon: '●', label: 'Multiplayer: ja' },
  eingeschraenkt: { icon: '◐', label: 'Multiplayer: eingeschränkt' },
  nein: { icon: '○', label: 'Multiplayer: nein' },
  lokal: { icon: '◌', label: 'Läuft lokal' },
};

export function MpBadge({ mp, compact = false }: { mp: Multiplayer; compact?: boolean }) {
  const info = MP[mp.status];
  return (
    <span className={`mp mp-${mp.status}`} title={`${info.label}. ${mp.hinweis}`}>
      <span aria-hidden>{info.icon}</span>
      {!compact && <span>{info.label}</span>}
    </span>
  );
}

export function IssueCount({ errors, warnings }: { errors: number; warnings: number }) {
  if (!errors && !warnings) return <span className="dot ok" title="Keine Hinweise" />;
  return (
    <span className="counts">
      {errors > 0 && <span className="count err" title={`${errors} Fehler`}>{errors}</span>}
      {warnings > 0 && <span className="count warn" title={`${warnings} Hinweise`}>{warnings}</span>}
    </span>
  );
}
