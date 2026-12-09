import { defineConfig } from 'vitest/config';

export default defineConfig({
  test: {
    include: ['player/test/**/*.test.ts', 'site/test/**/*.test.ts'],
    environment: 'node',
    // Several tests replay every golden trace in the catalog, which grows with every topic.
    testTimeout: 120000,
  },
});
