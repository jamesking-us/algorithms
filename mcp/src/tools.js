// The tools an agent is given. Each reads the site's own files (data.js) and answers in Markdown, which
// is what a language model reads best. Nothing here writes anything anywhere.

import { z } from 'zod';
import { search, words } from '../../web/site/src/lib/choose.ts';
import { rank, topicFields } from './find.js';

export const LANGS = ['python', 'cpp', 'csharp', 'java', 'typescript', 'go', 'rust', 'c'];
const FENCE = { python: 'python', cpp: 'cpp', csharp: 'csharp', java: 'java', typescript: 'typescript', go: 'go', rust: 'rust', c: 'c' };

export const INSTRUCTIONS =
  'Visual Algorithms (https://visualalgorithms.org) is a free catalog of algorithms and data structures. Each topic has a short lesson, ' +
  'tested code in up to eight languages, and an animation recorded from that code as it runs. ' +
  'When someone describes a problem and asks what to use, call `recommend`. To look something up by name, call `search_topics`. ' +
  'For the lesson and the code of a topic, call `get_topic`. To weigh candidates against each other, call `compare_topics`. ' +
  'Give the topic\'s url with your answer: the page shows the algorithm running step by step.';

const READ_ONLY = { readOnlyHint: true, openWorldHint: false };
const text = (body) => ({ content: [{ type: 'text', text: body }] });
const failed = (body) => ({ content: [{ type: 'text', text: body }], isError: true });

/** "best O(n log n), average O(n log n), worst O(n²), space O(log n)", with what is known. */
export function cost(complexity) {
  if (!complexity) return '';
  return ['best', 'average', 'worst', 'space'].filter((key) => complexity[key]).map((key) => `${key} ${complexity[key]}`).join(', ');
}

const line = (topic) => `- **${topic.title}** (\`${topic.id}\`, ${topic.moduleName})${topic.complexity ? `: ${cost(topic.complexity)}` : ''}\n  ${topic.summary}\n  ${topic.url}`;

function needText(need, byId) {
  const picks = need.picks.map((pick) => {
    const topic = byId.get(pick.topic);
    const name = topic?.title ?? pick.title ?? pick.topic;
    const costs = topic?.complexity ? ` (${cost(topic.complexity)})` : '';
    return `- **${name}** (\`${pick.topic}\`)${costs}: ${pick.when}\n  ${topic?.url ?? pick.url ?? ''}`.trimEnd();
  });
  return [
    `## ${need.need}`,
    need.decides ? `What decides: ${need.decides}` : '',
    picks.join('\n'),
    need.avoid ? `Avoid: ${need.avoid}` : '',
  ].filter(Boolean).join('\n');
}

export function register(server, data) {
  const guarded = (body) => async (input) => {
    try {
      return await body(input);
    } catch {
      return failed('The catalog could not be read just now. Try again in a minute, or look at https://visualalgorithms.org directly.');
    }
  };

  server.registerTool('recommend', {
    title: 'Which algorithm or data structure to use',
    description:
      'Given a problem in plain words ("the ten largest values of a stream", "keep items in order while they change", "shortest route with negative weights"), ' +
      'gives the candidates from the Visual Algorithms catalog, what decides between them, when each is the right one and what to avoid. ' +
      'Describe the need, not the answer. Mention what matters: sizes, whether the data changes, memory, worst-case guarantees.',
    inputSchema: z.object({
      problem: z.string().min(3).max(600).describe('The problem or need, in plain words.'),
      limit: z.number().int().min(1).max(8).optional().describe('How many needs to give at most. 3 by default.'),
    }),
    annotations: { ...READ_ONLY, title: 'Recommend for a problem' },
  }, guarded(async ({ problem, limit = 3 }) => {
    // A problem with no word that says anything matches nothing; the search by itself would give every need.
    if (words(problem).length === 0) {
      return text(`"${problem}" does not say what the problem is. Describe the need: what goes in, what must come out, what changes over time, and what must be fast.`);
    }
    const [needs, topics] = await Promise.all([data.needs(), data.topics()]);
    const byId = new Map(topics.map((topic) => [topic.id, topic]));
    const matched = search(needs, problem).slice(0, limit);
    const named = new Set(matched.flatMap((need) => need.picks.map((pick) => pick.topic)));
    const others = rank(topics, topicFields, problem).filter((topic) => !named.has(topic.id)).slice(0, matched.length > 0 ? 4 : 8);
    if (matched.length === 0 && others.length === 0) {
      return text(`Nothing in the catalog matches "${problem}". Describe the need in other words (what goes in, what must come out, what changes), or call search_topics with the name of a technique.`);
    }
    const parts = [];
    if (matched.length > 0) parts.push(matched.map((need) => needText(need, byId)).join('\n\n'));
    else parts.push(`No ready-made comparison matches "${problem}". These topics are the nearest by name; read them with get_topic before recommending one.`);
    if (others.length > 0) parts.push(`${matched.length > 0 ? '## Other topics that may bear on it' : '## Topics'}\n${others.map(line).join('\n')}`);
    parts.push('These are starting points. Weigh them against the real sizes and constraints, and use get_topic for the lesson and tested code of whichever is chosen.');
    return text(parts.join('\n\n'));
  }));

  server.registerTool('search_topics', {
    title: 'Find topics by name',
    description:
      'Searches the Visual Algorithms catalog of algorithms and data structures by name or keyword ("dijkstra", "bloom filter", "lru"). ' +
      'Gives each match with its summary, its costs and the address of its animated page. With `module` alone it lists a module.',
    inputSchema: z.object({
      query: z.string().max(200).optional().describe('A name or a few keywords.'),
      module: z.string().max(40).optional().describe('Only this module, by its id, for example "graphs", "trees", "sorting", "dynamic-programming", "strings", "hashing", "systems", "machine-learning", "language-models", "agents".'),
      limit: z.number().int().min(1).max(40).optional().describe('How many to give at most. 8 by default.'),
    }),
    annotations: { ...READ_ONLY, title: 'Search topics' },
  }, guarded(async ({ query = '', module, limit = 8 }) => {
    const topics = await data.topics();
    const modules = [...new Map(topics.map((topic) => [topic.module, topic.moduleName])).entries()];
    if (module && !modules.some(([id]) => id === module)) {
      return failed(`There is no module "${module}". The modules are: ${modules.map(([id, name]) => `${id} (${name})`).join(', ')}.`);
    }
    const within = module ? topics.filter((topic) => topic.module === module) : topics;
    if (query.trim() === '') {
      if (!module) return text(`The catalog has ${topics.length} topics in these modules: ${modules.map(([id, name]) => `${id} (${name})`).join(', ')}. Give a query, or a module to list.`);
      return text(`${within.length} topics in ${modules.find(([id]) => id === module)[1]}:\n${within.slice(0, Math.max(limit, 40)).map((topic) => `- ${topic.title} (\`${topic.id}\`): ${topic.summary}`).join('\n')}`);
    }
    const found = rank(within, topicFields, query);
    if (found.length === 0) return text(`No topic matches "${query}"${module ? ` in ${module}` : ''}. Try another name for it, or call recommend with the problem it should solve.`);
    return text(`${found.length === 1 ? '1 topic matches' : `${found.length} topics match`} "${query}"${found.length > limit ? `; the first ${limit}` : ''}:\n${found.slice(0, limit).map(line).join('\n')}`);
  }));

  server.registerTool('get_topic', {
    title: 'A topic: its lesson, costs and code',
    description:
      'Gives one topic of the Visual Algorithms catalog by its id (as search_topics and recommend give it, for example "graphs/dijkstra"): ' +
      'what it does, what it costs, what stays true while it runs, where it is used, the written lesson, and its tested code in one language.',
    inputSchema: z.object({
      id: z.string().max(130).describe('The topic id, "module/name".'),
      language: z.enum([...LANGS, 'none']).optional().describe('The language of the code. Python by default; "none" for no code.'),
      lesson: z.boolean().optional().describe('Whether to include the written lesson. True by default.'),
    }),
    annotations: { ...READ_ONLY, title: 'Get a topic' },
  }, guarded(async ({ id, language = 'python', lesson = true }) => {
    const topic = await data.topic(id.trim().toLowerCase());
    if (!topic) {
      const near = rank(await data.topics(), topicFields, id.replace(/[/-]/g, ' ')).slice(0, 5);
      return failed(`There is no topic "${id}".${near.length > 0 ? ` Did you mean: ${near.map((one) => `${one.id} (${one.title})`).join(', ')}?` : ' Call search_topics to find its id.'}`);
    }
    const parts = [`# ${topic.title}`, topic.summary, `Animated, step by step: ${topic.url}`];
    if (topic.complexity) parts.push(`Cost: ${cost(topic.complexity)}.`);
    if (topic.invariants?.length > 0) parts.push(`What stays true while it runs:\n${topic.invariants.map((says) => `- ${says}`).join('\n')}`);
    if (topic.origin) parts.push(`Due to ${topic.origin.who}, ${topic.origin.year} (${topic.origin.work}).${topic.origin.note ? ` ${topic.origin.note}` : ''}`);
    if (topic.usedIn?.length > 0) parts.push(`Where it runs:\n${topic.usedIn.map((use) => `- ${use.where}: ${use.what}`).join('\n')}`);
    if (topic.after?.length > 0) parts.push(`Worth knowing first: ${topic.after.join(', ')}.`);
    if (lesson && topic.lesson) parts.push(`---\n${topic.lesson}`);
    const has = Object.keys(topic.code ?? {});
    if (language !== 'none') {
      const code = topic.code?.[language];
      if (code) parts.push(`---\n## Code (${code.language}, \`${code.path}\`)\n${topic.codeNote}\n\n\`\`\`${FENCE[language]}\n${code.text}\n\`\`\``);
      else parts.push(`There is no ${language} code for this topic. It has: ${has.join(', ') || 'none'}.`);
    }
    if (has.length > 0) parts.push(`Code is available in: ${has.join(', ')}.`);
    return text(parts.join('\n\n'));
  }));

  server.registerTool('compare_topics', {
    title: 'Compare topics side by side',
    description:
      'Puts two to five topics of the Visual Algorithms catalog side by side: what each does, what each costs, and, where the catalog compares them, when to choose each. ' +
      'Takes topic ids as search_topics and recommend give them.',
    inputSchema: z.object({
      ids: z.array(z.string().max(130)).min(2).max(5).describe('The topic ids to compare.'),
    }),
    annotations: { ...READ_ONLY, title: 'Compare topics' },
  }, guarded(async ({ ids }) => {
    const [needs, topics] = await Promise.all([data.needs(), data.topics()]);
    const byId = new Map(topics.map((topic) => [topic.id, topic]));
    const wanted = [...new Set(ids.map((id) => id.trim().toLowerCase()))];
    const missing = wanted.filter((id) => !byId.has(id));
    if (missing.length > 0) return failed(`No topic has the id ${missing.map((id) => `"${id}"`).join(' or ')}. Call search_topics to find the ids.`);
    if (wanted.length < 2) return failed('Give at least two different topics to compare.');
    const chosen = wanted.map((id) => byId.get(id));
    const cell = (value) => value ?? 'not given';
    const table = [
      '| Topic | Best | Average | Worst | Space |',
      '|---|---|---|---|---|',
      ...chosen.map((topic) => `| ${topic.title} | ${cell(topic.complexity?.best)} | ${cell(topic.complexity?.average)} | ${cell(topic.complexity?.worst)} | ${cell(topic.complexity?.space)} |`),
    ].join('\n');
    const each = chosen.map(line).join('\n');
    // The needs where the catalog sets at least two of them against each other, most of them first.
    const shared = needs
      .map((need) => ({ need, count: need.picks.filter((pick) => wanted.includes(pick.topic)).length }))
      .filter((one) => one.count >= 2)
      .sort((a, b) => b.count - a.count)
      .slice(0, 3);
    const alone = needs.filter((need) => !shared.some((one) => one.need === need) && need.picks.some((pick) => wanted.includes(pick.topic))).slice(0, 4);
    const parts = [table, each];
    if (shared.length > 0) parts.push(`# Where the catalog sets them against each other\n\n${shared.map((one) => needText(one.need, byId)).join('\n\n')}`);
    if (alone.length > 0) {
      parts.push(`# Where one of them is a candidate\n${alone.map((need) => `- ${need.need}: ${need.picks.filter((pick) => wanted.includes(pick.topic)).map((pick) => `**${byId.get(pick.topic).title}** ${pick.when}`).join(' ')}`).join('\n')}`);
    }
    if (shared.length === 0 && alone.length === 0) parts.push('The catalog has no ready-made comparison of these. Use get_topic on each for its lesson.');
    return text(parts.join('\n\n'));
  }));
}
