// The groups of `catalog/lab.json` with the TypeScript of every topic in them, for the pages that run
// topics in the browser: races, and the growth panel of a topic page. Fetched when it is needed.
import type { APIRoute } from 'astro';
import type { Group } from '../lib/arena';
import { labs, source, topics } from '../lib/catalog';

export const GET: APIRoute = () => {
  const byId = new Map(topics().map((topic) => [topic.id, topic]));
  const groups: Group[] = labs().map((lab) => ({
    ...lab,
    topics: lab.topics.flatMap((id) => {
      const topic = byId.get(id);
      const code = topic && source(topic, 'typescript');
      return topic && code ? [{ id, title: topic.title, complexity: topic.complexity ?? {}, source: `${code}\n` }] : [];
    }),
  }));
  return new Response(JSON.stringify(groups), { headers: { 'Content-Type': 'application/json; charset=utf-8' } });
};
