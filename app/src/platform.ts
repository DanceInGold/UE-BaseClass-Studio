import type { Credentials } from '@bcs/protocol';

/** Läuft die Oberfläche in der Desktop-Hülle (Tauri) oder im Browser? */
export const isDesktop = typeof window !== 'undefined' && '__TAURI_INTERNALS__' in window;

/**
 * Liest Port und Token aus `Saved/BaseClassStudio/session.json` im Projektordner.
 * Das kann nur die Desktop-Hülle, der Browser darf nicht auf die Platte.
 */
export async function readSession(projectDir: string): Promise<Credentials> {
  const { invoke } = await import('@tauri-apps/api/core');
  return invoke<Credentials>('read_session', { projectDir });
}
