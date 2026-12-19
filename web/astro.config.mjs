import { defineConfig } from 'astro/config';

// The site is static and is served from the root of its own domain. To publish under a path
// instead (for example a GitHub Pages project site), set SITE_URL and SITE_BASE=/that-path.
export default defineConfig({
  srcDir: './site/src',
  publicDir: './site/public',
  outDir: './dist',
  site: process.env.SITE_URL ?? 'https://visualalgorithms.org',
  base: process.env.SITE_BASE ?? '/',
  trailingSlash: 'always',
  devToolbar: { enabled: false },
});
