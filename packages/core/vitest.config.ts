import { defineConfig } from 'vitest/config';

export default defineConfig({
  test: {
    include: ['test/**/*.test.ts'],
    // Die Testmatrix umfasst über tausend Klassen, das Erzeugen dauert auf langsamen Runnern länger als 5 s
    testTimeout: 60000,
  },
});
