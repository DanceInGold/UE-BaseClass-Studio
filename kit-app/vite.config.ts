/// <reference types="vitest/config" />
import { defineConfig } from 'vite';
import react from '@vitejs/plugin-react';

// Regeln und Plätze der Module kommen direkt aus dem Blender-Plugin, damit beide nie auseinanderlaufen.
export default defineConfig({
  plugins: [react()],
  server: { port: 1430, strictPort: true, fs: { allow: ['..'] } },
  clearScreen: false,
  build: { target: 'es2022', outDir: 'dist', chunkSizeWarningLimit: 1200 },
  test: { include: ['test/**/*.test.mjs'] },
});
