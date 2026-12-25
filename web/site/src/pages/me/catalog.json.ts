// The topics of each module and course, for a topic page to work out which badge has just been earned.
import type { APIRoute } from 'astro';
import { outline } from '../../lib/catalog';

export const GET: APIRoute = () => new Response(JSON.stringify(outline()), { headers: { 'Content-Type': 'application/json' } });
