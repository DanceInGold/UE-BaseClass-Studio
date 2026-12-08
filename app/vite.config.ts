/// <reference types="vitest/config" />
import { defineConfig } from 'vite';
import react from '@vitejs/plugin-react';
import { fileURLToPath } from 'node:url';

// Die App nutzt @bcs/core direkt aus den Quellen, damit Änderungen am Generator sofort in der
// Vorschau landen. Presets und der Beispiel-Workspace werden aus dem Repo eingebunden.
export default defineConfig({
  plugins: [react()],
  resolve: {
    alias: {
      '@bcs/core': fileURLToPath(new URL('../packages/core/src/index.ts', import.meta.url)),
      '@bcs/protocol': fileURLToPath(new URL('../packages/protocol/src/index.ts', import.meta.url)),
    },
  },
  server: {
    port: 1420,
    strictPort: true,
    fs: { allow: ['..'] },
  },
  clearScreen: false,
  build: {
    target: 'es2022',
    outDir: 'dist',
  },
  test: {
    include: ['src/**/*.test.ts'],
  },
});
