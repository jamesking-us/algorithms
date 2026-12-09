import { defineConfig } from 'astro/config';

// The site is static. `base` defaults to the GitHub Pages project path; override it with
// SITE_BASE=/ for a root deployment or local preview.
export default defineConfig({
  srcDir: './site/src',
  publicDir: './site/public',
  outDir: './dist',
  site: process.env.SITE_URL ?? 'https://jamesking-us.github.io',
  base: process.env.SITE_BASE ?? '/algorithms',
  trailingSlash: 'always',
  devToolbar: { enabled: false },
});
