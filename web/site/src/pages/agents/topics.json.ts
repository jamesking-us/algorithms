// Every topic in one file, for programs: see lib/agents.ts.
import type { APIRoute } from 'astro';
import { index } from '../../lib/agents';

export const GET: APIRoute = ({ site }) => {
  const origin = site!.origin;
  const body = {
    about: 'Visual Algorithms: every topic of the catalog. Each has a lesson, tested code in up to eight languages and an animation recorded from that code. `data` is the file with the lesson and the code; `url` is the page with the animation.',
    choose: `${origin}/choose.json`,
    topics: index(origin),
  };
  return new Response(JSON.stringify(body), { headers: { 'Content-Type': 'application/json; charset=utf-8' } });
};
