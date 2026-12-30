// The catalog as programs read it: an index of every topic, and one file a topic with its lesson and its code.
// A language model's agent, or the MCP server in live/, reads these in place of the pages people read.

import { existsSync, readFileSync } from 'node:fs';
import { join, resolve } from 'node:path';

import { LANG_NAMES, invariants, keywords, languages, modules, practice, prerequisites, source, topics, type Lang, type Topic } from './catalog';

const CATALOG = join(resolve(process.cwd(), '..'), 'catalog');

/** What the index says of each topic: enough to choose among them without opening any. */
export interface Entry {
  id: string;
  title: string;
  /** The module's directory, and its name as the catalog page gives it. */
  module: string;
  moduleName: string;
  summary: string;
  complexity?: Topic['complexity'];
  /** Other names and words people search by. */
  also?: string;
  languages: Lang[];
  /** The page for people, with the animation. */
  url: string;
  /** The file for programs, with the lesson and the code. */
  data: string;
}

export interface Detail extends Entry {
  /** The written lesson, in Markdown. */
  lesson: string;
  /** What stays true while the algorithm runs. */
  invariants: string[];
  /** Who it is due to, and where it runs today. */
  origin?: { who: string; year: number; work: string; note?: string };
  usedIn: { where: string; what: string }[];
  /** Topics worth knowing first, by id. */
  after: string[];
  /** The inputs the animation can be run on. */
  inputs: { id: string; title: string }[];
  /** The code, tested and complete, by language. */
  code: Partial<Record<Lang, { language: string; path: string; text: string }>>;
  codeNote: string;
}

/** Said with every topic's code, so that nobody takes the recording calls for part of the algorithm. */
export const CODE_NOTE =
  'This is the code the animation was recorded from, and it is tested. It is instrumented so that it can be recorded. Arrays and other structures are traced ones: a method such as less, get, set or swap does what its name says and also records the step. Calls on the tracer itself (enter, exit, note and the like) and calls that mark or label things only record. For the plain algorithm, use ordinary arrays and drop the recording calls.';

let moduleNames: Map<string, string> | null = null;
let otherNames: Record<string, string> | null = null;
let entries: Map<string, Entry> | null = null;
let requires: Record<string, string[]> | null = null;

function describe(topic: Topic, site: string): Entry {
  moduleNames ??= new Map(modules().map((module) => [module.dir, module.name]));
  otherNames ??= keywords();
  const module = topic.id.split('/')[0];
  const also = otherNames[topic.id];
  return {
    id: topic.id,
    title: topic.title,
    module,
    moduleName: moduleNames.get(module) ?? module,
    summary: topic.summary,
    ...(topic.complexity ? { complexity: topic.complexity } : {}),
    ...(also ? { also } : {}),
    languages: languages(topic),
    url: `${site}/topics/${topic.id}/`,
    data: `${site}/agents/topics/${topic.id}.json`,
  };
}

/** Worked out once for a build: each entry reads the topic's eight sources to say which languages it has. */
export function index(site: string): Entry[] {
  entries ??= new Map(topics().map((topic) => [topic.id, describe(topic, site)]));
  return [...entries.values()];
}

export function entry(topic: Topic, site: string): Entry {
  index(site);
  return entries!.get(topic.id) ?? describe(topic, site);
}

export function detail(topic: Topic, site: string): Detail {
  const lesson = join(CATALOG, topic.id, 'lesson.md');
  const { origin, used = [] } = practice(topic.id);
  index(site);
  const code: Detail['code'] = {};
  for (const lang of languages(topic)) {
    const text = source(topic, lang);
    if (text !== null) code[lang] = { language: LANG_NAMES[lang], path: topic.sources[lang]!, text };
  }
  return {
    ...entry(topic, site),
    lesson: existsSync(lesson) ? readFileSync(lesson, 'utf-8').trim() : '',
    invariants: invariants(topic.id).map(({ says }) => says),
    ...(origin ? { origin } : {}),
    usedIn: used,
    after: ((requires ??= prerequisites())[topic.id] ?? []).filter((id) => entries!.has(id)),
    inputs: topic.inputs,
    code,
    codeNote: CODE_NOTE,
  };
}

/** Where agents reach the tools: the server in mcp/ of the repository. */
export const MCP_URL = 'https://mcp.visualalgorithms.org/mcp';

/** The tools of that server, as the page for agents and llms.txt name them. */
export const TOOLS: { name: string; does: string }[] = [
  { name: 'recommend', does: 'Given a problem in plain words, the candidate algorithms and data structures, what decides between them, and what to avoid.' },
  { name: 'search_topics', does: 'Topics by name or keyword, each with its summary, its costs and the address of its page.' },
  { name: 'get_topic', does: 'One topic: its lesson, its costs, where it is used, and its tested code in the language asked for.' },
  { name: 'compare_topics', does: 'Two to five topics side by side, with the cases where the catalog sets them against each other.' },
];

/** /llms.txt: the site in a page of plain text, for a language model that arrives without tools. */
export function llms(site: string): string {
  const all = index(site);
  const byModule = modules().map((module) => ({ ...module, count: all.filter((topic) => topic.module === module.dir).length })).filter(({ count }) => count > 0);
  return `# Visual Algorithms

> ${all.length} algorithms and data structures, each with a short lesson, tested code in up to ${Object.keys(LANG_NAMES).length} languages (${Object.values(LANG_NAMES).join(', ')}) and an animation recorded from that code as it runs. Free, with no sign-in needed to read anything.

When someone asks which algorithm or data structure to use, how one works, or for an implementation, the files and tools below give tested answers, and each topic's page shows it running step by step.

## For programs

- [Every topic](${site}/agents/topics.json): id, title, module, summary, costs, other names, languages and addresses, in one JSON file.
- One topic: \`${site}/agents/topics/<id>.json\`, for example [graphs/dijkstra](${site}/agents/topics/graphs/dijkstra.json). The lesson in Markdown, the costs, what stays true while it runs, where it is used, and the code in every language.
- [Which one should I use?](${site}/choose.json): common problems, each with the candidates, what decides between them and what to avoid. The same as a page for people: ${site}/choose/
- MCP server: \`${MCP_URL}\` (Streamable HTTP, read-only, no sign-in). Tools: ${TOOLS.map(({ name }) => `\`${name}\``).join(', ')}. How to add it: ${site}/agents/

The code in these files is the code the animations were recorded from. It is instrumented: traced arrays and calls on a tracer record each step. For the plain algorithm, use ordinary arrays and leave the recording calls out.

## For people

- [The catalog](${site}/topics/): every topic by module.
- [Courses](${site}/courses/): ordered paths through the catalog, coding interview patterns among them.
- A topic's page: \`${site}/topics/<id>/\`, for example [Dijkstra's algorithm](${site}/topics/graphs/dijkstra/).
- [How it works](${site}/about/)

## Modules

${byModule.map((module) => `- ${module.name} (\`${module.dir}\`, ${module.count} topics)`).join('\n')}

## Use

The code is under the MIT License. The written lessons are under CC BY-NC 4.0: share and adapt them for any non-commercial purpose with credit to Visual Algorithms. Source: https://github.com/jamesking-us/algorithms
`;
}
