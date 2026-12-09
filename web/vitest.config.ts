import { defineConfig } from 'vitest/config';

export default defineConfig({
  test: {
    include: ['player/test/**/*.test.ts', 'site/test/**/*.test.ts'],
    environment: 'node',
  },
});
