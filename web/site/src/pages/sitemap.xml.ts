// The list of pages for search engines: every page a reader can land on, and none of the embeds.
import type { APIRoute } from 'astro';
import { badges } from '../lib/badges';
import { base, outline, topics } from '../lib/catalog';
import { empty } from '../lib/progress';

const PAGES = ['', 'map/', 'courses/', 'concepts/', 'choose/', 'compare/', 'race/', 'lab/', 'lecture/', 'join/', 'handout/', 'me/', 'review/', 'agents/', 'about/'];

export const GET: APIRoute = ({ site }) => {
  const paths = [...PAGES, ...topics().map((topic) => `topics/${topic.id}/`), ...badges(empty(), outline(), 0).map((badge) => `badge/${badge.id}/`)];
  const urls = paths.map((path) => `  <url><loc>${new URL(`${base()}${path}`, site).href}</loc></url>`);
  const xml = `<?xml version="1.0" encoding="UTF-8"?>\n<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">\n${urls.join('\n')}\n</urlset>\n`;
  return new Response(xml, { headers: { 'Content-Type': 'application/xml; charset=utf-8' } });
};
