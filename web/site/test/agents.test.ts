import { describe, expect, it } from 'vitest';

import { CODE_NOTE, TOOLS, detail, index, llms } from '../src/lib/agents';
import { LANGS, topics } from '../src/lib/catalog';

const SITE = 'https://example.test';

describe('the catalog as programs read it', () => {
  const all = index(SITE);

  it('lists every topic once, with what is needed to choose among them', () => {
    expect(all.map(({ id }) => id)).toEqual(topics().map(({ id }) => id));
    expect(new Set(all.map(({ id }) => id)).size).toBe(all.length);
    for (const entry of all) {
      expect(entry.title, entry.id).toBeTruthy();
      expect(entry.summary.length, entry.id).toBeGreaterThan(20);
      expect(entry.moduleName, entry.id).not.toBe(entry.module);
      expect(entry.url).toBe(`${SITE}/topics/${entry.id}/`);
      expect(entry.data).toBe(`${SITE}/agents/topics/${entry.id}.json`);
      expect(entry.languages.length, entry.id).toBeGreaterThan(0);
    }
  });

  it('stays small enough to be read in one go', () => {
    // A program fetches this on every cold start: the lessons and the code are in the files of the topics.
    expect(JSON.stringify(all).length).toBeLessThan(700_000);
    expect(all.some((entry) => 'lesson' in entry || 'code' in entry)).toBe(false);
  });

  it('gives a topic its lesson, its code in each language, and what is known of it', () => {
    const topic = topics().find(({ id }) => id === 'sorting/quicksort')!;
    const one = detail(topic, SITE);
    expect(one.lesson).toMatch(/pivot/i);
    expect(one.lesson.startsWith('---')).toBe(false);
    expect(Object.keys(one.code)).toEqual([...LANGS]);
    expect(one.code.python!.text).toMatch(/def /);
    expect(one.code.rust!.text).toMatch(/fn /);
    expect(one.code.python!.language).toBe('Python');
    expect(one.code.python!.path).toMatch(/\.py$/);
    expect(one.complexity?.worst).toBeTruthy();
    expect(one.origin?.who).toMatch(/Hoare/);
    expect(one.usedIn.length).toBeGreaterThan(0);
    expect(one.inputs.length).toBeGreaterThan(0);
    expect(one.codeNote).toBe(CODE_NOTE);
  });

  it('names only topics that exist as worth knowing first', () => {
    const ids = new Set(all.map(({ id }) => id));
    for (const topic of topics().slice(0, 80)) for (const id of detail(topic, SITE).after) expect(ids.has(id), `${topic.id} after ${id}`).toBe(true);
  });
});

describe('llms.txt', () => {
  const text = llms(SITE);

  it('says how many topics there are and where the files and the tools are', () => {
    expect(text.startsWith('# Visual Algorithms\n')).toBe(true);
    expect(text).toContain(`${topics().length} algorithms and data structures`);
    expect(text).toContain(`${SITE}/agents/topics.json`);
    expect(text).toContain(`${SITE}/choose.json`);
    expect(text).toContain('https://mcp.visualalgorithms.org/mcp');
    for (const { name } of TOOLS) expect(text).toContain(`\`${name}\``);
  });

  it('lists the modules with their counts, which add up', () => {
    const counts = [...text.matchAll(/^- .+ \(`[a-z-]+`, (\d+) topics\)$/gm)].map((match) => Number(match[1]));
    expect(counts.reduce((sum, n) => sum + n, 0)).toBe(topics().length);
  });
});
