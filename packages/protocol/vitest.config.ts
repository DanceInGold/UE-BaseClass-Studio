import { defineConfig } from 'vitest/config';
import { fileURLToPath } from 'node:url';

const src = (path: string) => fileURLToPath(new URL(path, import.meta.url));

// Tests laufen gegen die Quellen der Nachbarpakete, damit vorher nichts gebaut sein muss.
export default defineConfig({
  resolve: {
    alias: [
      { find: /^@bcs\/core$/, replacement: src('../core/src/index.ts') },
      { find: /^@bcs\/core\/node$/, replacement: src('../core/src/node.ts') },
      { find: /^@bcs\/protocol$/, replacement: src('../protocol/src/index.ts') },
    ],
  },
  test: { include: ['test/**/*.test.ts'], passWithNoTests: true },
});
