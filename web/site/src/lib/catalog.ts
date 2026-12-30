// Reads the catalog from the repository at build time.

import { existsSync, readFileSync, readdirSync } from 'node:fs';
import { join, resolve } from 'node:path';

import type { GroupSpec } from './arena';
import type { Outline } from './badges';
import type { NeedGroup } from './choose';
import { graph, type Graph } from './map';

/** Every language a topic can be implemented in, in the order of the source tabs. */
export type Lang = 'python' | 'cpp' | 'csharp' | 'java' | 'typescript' | 'go' | 'rust' | 'c';
export const LANGS: Lang[] = ['python', 'cpp', 'csharp', 'java', 'typescript', 'go', 'rust', 'c'];
export const LANG_NAMES: Record<Lang, string> = {
  python: 'Python',
  cpp: 'C++',
  csharp: 'C#',
  java: 'Java',
  typescript: 'TypeScript',
  go: 'Go',
  rust: 'Rust',
  c: 'C',
};

export interface Topic {
  id: string;
  title: string;
  module: string;
  tier: number;
  summary: string;
  complexity?: { best?: string; average?: string; worst?: string; space?: string };
  inputs: { id: string; title: string }[];
  sources: Partial<Record<Lang, string>>;
}

export interface PlannedTopic {
  id: string;
  title: string;
  tier: number;
}

export interface Module {
  letter: string;
  dir: string;
  name: string;
  topics: PlannedTopic[];
}

const ROOT = resolve(process.cwd(), '..');
const CATALOG = join(ROOT, 'catalog');

function walk(dir: string): string[] {
  return readdirSync(dir, { withFileTypes: true }).flatMap((entry) =>
    entry.isDirectory() ? walk(join(dir, entry.name)) : entry.name === 'topic.json' ? [join(dir, entry.name)] : [],
  );
}

let cache: Topic[] | null = null;

/** Every topic that has a catalog entry, i.e. is implemented. */
export function topics(): Topic[] {
  cache ??= walk(CATALOG)
    .map((path) => JSON.parse(readFileSync(path, 'utf-8')) as Topic)
    .sort((a, b) => a.id.localeCompare(b.id));
  return cache;
}

/** The planned catalog: every module and every topic the roadmap lists. */
export function modules(): Module[] {
  return JSON.parse(readFileSync(join(CATALOG, 'modules.json'), 'utf-8')).modules;
}

export interface Course {
  id: string;
  title: string;
  audience: string;
  summary: string;
  /** Each unit lists its topics in teaching order, as [topic id, note for the instructor]. */
  units: { title: string; topics: [string, string][] }[];
}

/** Course packs: playlists of topics in a teaching order, with a note on each. */
export function courses(): Course[] {
  return JSON.parse(readFileSync(join(CATALOG, 'courses.json'), 'utf-8')).courses;
}

export interface Concept {
  term: string;
  /** One line, in plain words. */
  gist: string;
  /** The topics where the term can be watched, best first. */
  topics: string[];
}

export interface ConceptGroup {
  title: string;
  blurb: string;
  terms: Concept[];
}

/** The vocabulary of language models and agents, each term with the topics that show it. */
export function concepts(): ConceptGroup[] {
  return JSON.parse(readFileSync(join(CATALOG, 'concepts.json'), 'utf-8')).groups;
}

/** The problems people arrive with, each with the topics that solve it: see lib/choose.ts. */
export function choices(): NeedGroup[] {
  return JSON.parse(readFileSync(join(CATALOG, 'choose.json'), 'utf-8')).groups;
}

/** The experiments of the complexity lab: groups of topics that take the same input. */
export function labs(): GroupSpec[] {
  return JSON.parse(readFileSync(join(CATALOG, 'lab.json'), 'utf-8'));
}

/** The address fragment of a term or group on the concepts page. */
export function anchor(name: string): string {
  return name.toLowerCase().replace(/\^/g, '-all-').replace(/@/g, '-at-').replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, '');
}

/** Other names people search for, by topic id. */
export function keywords(): Record<string, string> {
  const path = join(CATALOG, 'keywords.json');
  return existsSync(path) ? JSON.parse(readFileSync(path, 'utf-8')) : {};
}

/** A change to a topic's Python worth making in the editor, and what it shows. */
export interface Experiment {
  title: string;
  find: string;
  replace: string;
  change: string;
  watch: string;
  raises?: boolean;
}

let tries: Record<string, Experiment[]> | null = null;

/** The experiments suggested for a topic's Python source, if any. */
export function experiments(id: string): Experiment[] {
  if (!tries) {
    const path = join(CATALOG, 'experiments.json');
    tries = existsSync(path) ? JSON.parse(readFileSync(path, 'utf-8')).experiments : {};
  }
  return tries![id] ?? [];
}

/** Where a topic came from and where it runs today (catalog/practice/<module>.json). */
export interface Practice {
  origin?: { who: string; year: number; work: string; note?: string };
  used?: { where: string; what: string }[];
}

const practices = new Map<string, Record<string, Practice>>();

export function practice(id: string): Practice {
  const module = id.split('/')[0];
  if (!practices.has(module)) {
    const path = join(CATALOG, 'practice', `${module}.json`);
    practices.set(module, existsSync(path) ? JSON.parse(readFileSync(path, 'utf-8')) : {});
  }
  return practices.get(module)![id] ?? {};
}

let kept: Record<string, { says: string }[]> | null = null;

/** What stays true while a topic runs (catalog/invariants.json), for the player to show and check. */
export function invariants(id: string): { says: string }[] {
  if (!kept) {
    const path = join(CATALOG, 'invariants.json');
    kept = existsSync(path) ? JSON.parse(readFileSync(path, 'utf-8')).topics : {};
  }
  return kept![id] ?? [];
}

/** The languages a topic is implemented in, in tab order. */
export function languages(topic: Topic): Lang[] {
  return LANGS.filter((lang) => source(topic, lang) !== null);
}

/** Names joined for a sentence: "C++, C#, Java and Python". */
export function listed(names: string[]): string {
  return names.length < 2 ? names.join('') : `${names.slice(0, -1).join(', ')} and ${names[names.length - 1]}`;
}

let counts: { lang: Lang; name: string; topics: number }[] | null = null;

/** How many topics each language implements, in tab order. Languages with none are left out. */
export function languageCounts(): { lang: Lang; name: string; topics: number }[] {
  counts ??= LANGS.map((lang) => ({
    lang,
    name: LANG_NAMES[lang],
    topics: topics().filter((topic) => {
      const path = topic.sources[lang];
      return path !== undefined && existsSync(join(ROOT, path));
    }).length,
  })).filter((entry) => entry.topics > 0);
  return counts;
}

export function source(topic: Topic, lang: Lang): string | null {
  const path = topic.sources[lang];
  return path && existsSync(join(ROOT, path)) ? readFileSync(join(ROOT, path), 'utf-8').trimEnd() : null;
}

/** The site's base path with exactly one trailing slash. */
export function base(): string {
  return import.meta.env.BASE_URL.replace(/\/*$/, '/');
}

/** For each topic, the topics to understand first. A topic that is not in the file has none listed. */
export function prerequisites(): Record<string, string[]> {
  return JSON.parse(readFileSync(join(CATALOG, 'prerequisites.json'), 'utf-8')).topics;
}

/** The topics by module and by course, for the browser to work out badges with: only topics that have a page. */
export function outline(): Outline {
  const titles = new Map(topics().map(({ id, title }) => [id, title]));
  return {
    modules: modules().map(({ dir, name, topics }) => ({ id: dir, name, topics: topics.flatMap(({ id }): [string, string][] => (titles.has(id) ? [[id, titles.get(id)!]] : [])) })),
    courses: courses().map(({ id, title, units }) => ({ id, name: title, topics: [...new Set(units.flatMap((unit) => unit.topics.map(([topic]) => topic)))].filter((topic) => titles.has(topic)) })),
  };
}

let links: Graph | null = null;

/** The links between the topics that are ready, in the catalog's order. What is wrong with the data is said once. */
export function topicGraph(): Graph {
  if (!links) {
    const ready = new Map(topics().map((topic) => [topic.id, topic]));
    links = graph(
      modules().flatMap((module) => module.topics.flatMap(({ id }) => {
        const topic = ready.get(id);
        return topic ? [{ id, title: topic.title, module: module.dir }] : [];
      })),
      prerequisites(),
    );
    for (const warning of links.warnings) console.warn(`prerequisites: ${warning}`);
  }
  return links;
}
