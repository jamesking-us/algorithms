// The needs of `catalog/choose.json` for programs: as in the file, with the title and the address of every topic.
import type { APIRoute } from 'astro';
import { choices, topics } from '../lib/catalog';
import { titled } from '../lib/choose';

export const GET: APIRoute = () => {
  const titles = new Map(topics().map((topic) => [topic.id, topic.title]));
  const groups = titled(choices(), (id) => titles.get(id) ?? id, (id) => ({ url: `https://visualalgorithms.org/topics/${id}/` }));
  return new Response(JSON.stringify({ groups }), { headers: { 'Content-Type': 'application/json; charset=utf-8' } });
};
