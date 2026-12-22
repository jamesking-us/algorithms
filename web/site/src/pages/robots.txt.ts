// Every page may be crawled; the sitemap says which ones there are. The embeds mark themselves noindex.
import type { APIRoute } from 'astro';
import { base } from '../lib/catalog';

export const GET: APIRoute = ({ site }) =>
  new Response(`User-agent: *\nAllow: /\n\nSitemap: ${new URL(`${base()}sitemap.xml`, site).href}\n`, {
    headers: { 'Content-Type': 'text/plain; charset=utf-8' },
  });
