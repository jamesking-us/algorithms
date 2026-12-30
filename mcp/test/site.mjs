// A stand-in for the site, for the tests: the files the server reads, made from the catalog in this
// repository the way web/site/src/lib/agents.ts makes them. With MCP_SITE_DIR set to a built site
// (web/dist), those very files are served instead.

import { createServer } from 'node:http';
import { existsSync, readFileSync, readdirSync } from 'node:fs';
import { join, resolve } from 'node:path';

const ROOT = resolve(import.meta.dirname, '..', '..');
const CATALOG = join(ROOT, 'catalog');
const LANGS = { python: 'Python', cpp: 'C++', csharp: 'C#', java: 'Java', typescript: 'TypeScript', go: 'Go', rust: 'Rust', c: 'C' };

/** A need the catalog may not have yet, so that the tests have one whatever the state of catalog/choose.json. */
const SAMPLE = {
  groups: [{
    title: 'Keeping order',
    needs: [{
      id: 'top-k',
      need: 'Keep the k largest items of a stream',
      also: ['top k', 'k largest', 'leaderboard'],
      decides: 'Whether the items keep arriving, and how large k is beside n.',
      picks: [
        { topic: 'trees/binary-heap', when: 'A heap of k items: each arrival costs a logarithm of k.' },
        { topic: 'searching/quickselect', when: 'When everything is in memory at once: linear on average.' },
      ],
      avoid: 'Sorting everything, when k is small.',
    }],
  }],
};

function walk(dir) {
  return readdirSync(dir, { withFileTypes: true }).flatMap((entry) =>
    entry.isDirectory() ? walk(join(dir, entry.name)) : entry.name === 'topic.json' ? [join(dir, entry.name)] : []);
}

export function fromCatalog(origin) {
  const modules = new Map(JSON.parse(readFileSync(join(CATALOG, 'modules.json'), 'utf-8')).modules.map((module) => [module.dir, module.name]));
  const also = JSON.parse(readFileSync(join(CATALOG, 'keywords.json'), 'utf-8'));
  const topics = walk(CATALOG).map((path) => JSON.parse(readFileSync(path, 'utf-8'))).sort((a, b) => a.id.localeCompare(b.id));
  const entry = (topic) => {
    const module = topic.id.split('/')[0];
    return {
      id: topic.id, title: topic.title, module, moduleName: modules.get(module) ?? module, summary: topic.summary,
      ...(topic.complexity ? { complexity: topic.complexity } : {}), ...(also[topic.id] ? { also: also[topic.id] } : {}),
      languages: Object.keys(LANGS).filter((lang) => topic.sources[lang] && existsSync(join(ROOT, topic.sources[lang]))),
      url: `${origin}/topics/${topic.id}/`, data: `${origin}/agents/topics/${topic.id}.json`,
    };
  };
  const files = new Map();
  files.set('/agents/topics.json', () => ({ topics: topics.map(entry) }));
  const choose = join(CATALOG, 'choose.json');
  files.set('/choose.json', () => {
    const { groups } = existsSync(choose) ? JSON.parse(readFileSync(choose, 'utf-8')) : SAMPLE;
    const titles = new Map(topics.map((topic) => [topic.id, topic.title]));
    return { groups: groups.map((group) => ({ ...group, needs: group.needs.map((need) => ({ ...need, picks: need.picks.map((pick) => ({ ...pick, title: titles.get(pick.topic), url: `${origin}/topics/${pick.topic}/` })) })) })) };
  });
  for (const topic of topics) {
    files.set(`/agents/topics/${topic.id}.json`, () => {
      const one = entry(topic);
      const lesson = join(CATALOG, topic.id, 'lesson.md');
      return {
        ...one, lesson: existsSync(lesson) ? readFileSync(lesson, 'utf-8').trim() : '', invariants: [], usedIn: [], after: [], inputs: topic.inputs,
        code: Object.fromEntries(one.languages.map((lang) => [lang, { language: LANGS[lang], path: topic.sources[lang], text: readFileSync(join(ROOT, topic.sources[lang]), 'utf-8').trimEnd() }])),
        codeNote: 'This is the code the animation was recorded from.',
      };
    });
  }
  return (path) => (files.has(path) ? JSON.stringify(files.get(path)()) : null);
}

function fromBuild(dir) {
  return (path) => (!path.includes('..') && existsSync(join(dir, path)) ? readFileSync(join(dir, path), 'utf-8') : null);
}

/** Serve the files at a port. Gives the function that stops it. */
export async function site(port) {
  const origin = `http://127.0.0.1:${port}`;
  const read = process.env.MCP_SITE_DIR ? fromBuild(resolve(process.env.MCP_SITE_DIR)) : fromCatalog(origin);
  const server = createServer((request, answer) => {
    const body = read(new URL(request.url, origin).pathname);
    answer.writeHead(body === null ? 404 : 200, { 'Content-Type': body === null ? 'text/plain' : 'application/json; charset=utf-8' });
    answer.end(body ?? 'Not found');
  });
  await new Promise((done) => server.listen(port, '127.0.0.1', done));
  return () => server.close();
}
