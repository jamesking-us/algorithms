// The site in a page of plain text, for a language model that arrives without tools: see lib/agents.ts.
import type { APIRoute } from 'astro';
import { llms } from '../lib/agents';

export const GET: APIRoute = ({ site }) => new Response(llms(site!.origin), { headers: { 'Content-Type': 'text/plain; charset=utf-8' } });
