// The algorithm of each day, one small file a day, for the home page (see lib/today.ts): the page works
// out the number of its day, counted round the list, and fetches that one file.
import type { APIRoute } from 'astro';
import { modules, topics } from '../../lib/catalog';
import { days, type Day } from '../../lib/today';

export function getStaticPaths() {
  const names = new Map(modules().map((module) => [module.letter, module.name]));
  return days(topics(), names).map((day, k) => ({ params: { day: String(k) }, props: { day } }));
}

export const GET: APIRoute = ({ props }) =>
  new Response(JSON.stringify(props.day as Day), { headers: { 'Content-Type': 'application/json; charset=utf-8' } });
