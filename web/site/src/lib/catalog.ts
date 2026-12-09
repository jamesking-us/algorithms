// Reads the catalog from the repository at build time.

import { existsSync, readFileSync, readdirSync } from 'node:fs';
import { join, resolve } from 'node:path';

export type Lang = 'python' | 'cpp' | 'csharp' | 'java';
export const LANGS: Lang[] = ['python', 'cpp', 'csharp', 'java'];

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

/** Other names people search for, by topic id. */
export function keywords(): Record<string, string> {
  const path = join(CATALOG, 'keywords.json');
  return existsSync(path) ? JSON.parse(readFileSync(path, 'utf-8')) : {};
}

export function source(topic: Topic, lang: Lang): string | null {
  const path = topic.sources[lang];
  return path && existsSync(join(ROOT, path)) ? readFileSync(join(ROOT, path), 'utf-8').trimEnd() : null;
}

/** The site's base path with exactly one trailing slash. */
export function base(): string {
  return import.meta.env.BASE_URL.replace(/\/*$/, '/');
}
