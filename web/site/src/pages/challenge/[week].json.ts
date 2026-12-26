// The challenge of each week, one small file a week (see lib/challenge.ts): a page works out the number
// of its week, counted round the list, and fetches that one file.
import type { APIRoute } from 'astro';
import type { Challenge } from '../../lib/challenge';
import { challenges } from '../../lib/challenges';

export function getStaticPaths() {
  return challenges().map((challenge, k) => ({ params: { week: String(k) }, props: { challenge } }));
}

export const GET: APIRoute = ({ props }) =>
  new Response(JSON.stringify(props.challenge as Challenge), { headers: { 'Content-Type': 'application/json; charset=utf-8' } });
