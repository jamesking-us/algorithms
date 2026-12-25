// The data the site adds around each topic: where it came from and where it runs, and what to
// understand first. Both are written by hand, so their shape is held here.

import { existsSync, readdirSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

const CATALOG = join(__dirname, '..', '..', '..', 'catalog');
const read = (...path: string[]) => JSON.parse(readFileSync(join(CATALOG, ...path), 'utf-8'));

const topics: string[] = [];
for (const module of readdirSync(CATALOG, { withFileTypes: true })) {
  if (!module.isDirectory()) continue;
  for (const topic of readdirSync(join(CATALOG, module.name), { withFileTypes: true })) {
    if (topic.isDirectory() && existsSync(join(CATALOG, module.name, topic.name, 'topic.json'))) topics.push(`${module.name}/${topic.name}`);
  }
}

describe('where each topic came from and where it runs', () => {
  const files = readdirSync(join(CATALOG, 'practice')).filter((name) => name.endsWith('.json'));
  const entries = new Map<string, { origin?: Record<string, unknown>; used?: { where: string; what: string }[] }>();
  for (const file of files) for (const [id, entry] of Object.entries(read('practice', file))) entries.set(id, entry as never);

  it('has an entry for every topic, in its own module file, and for nothing else', () => {
    for (const file of files) {
      for (const id of Object.keys(read('practice', file))) expect(id.split('/')[0], id).toBe(file.replace('.json', ''));
    }
    expect([...entries.keys()].sort()).toEqual([...topics].sort());
  });

  it('names who, when and what for an origin, and keeps each use short', () => {
    for (const [id, entry] of entries) {
      expect(Object.keys(entry).every((key) => key === 'origin' || key === 'used'), id).toBe(true);
      if (entry.origin) {
        const { who, year, work, note, ...rest } = entry.origin;
        expect(Object.keys(rest), id).toEqual([]);
        expect(typeof who === 'string' && who.length > 1, id).toBe(true);
        expect(Number.isInteger(year) && (year as number) > -400 && (year as number) <= 2026, `${id}: year ${year}`).toBe(true);
        expect(typeof work === 'string' && work.length > 1, id).toBe(true);
        if (note !== undefined) expect(typeof note === 'string' && note.length > 3 && note.length <= 240, `${id}: note`).toBe(true);
      }
      const used = entry.used ?? [];
      expect(used.length, id).toBeLessThanOrEqual(3);
      for (const use of used) {
        expect(Object.keys(use).sort(), id).toEqual(['what', 'where']);
        expect(use.where.length >= 1 && use.where.length <= 60, `${id}: ${use.where}`).toBe(true);
        expect(use.what.length > 10 && use.what.length <= 140, `${id}: ${use.what}`).toBe(true);
      }
      expect(JSON.stringify(entry), `${id}: no addresses`).not.toMatch(/https?:|www\./);
    }
  });
});

describe('what to understand first', () => {
  const links: Record<string, string[]> = read('prerequisites.json').topics;

  it('lists every topic, with up to three topics that exist', () => {
    expect(Object.keys(links).sort()).toEqual([...topics].sort());
    for (const [id, before] of Object.entries(links)) {
      expect(before.length, id).toBeLessThanOrEqual(3);
      expect(new Set(before).size, id).toBe(before.length);
      for (const other of before) {
        expect(other in links, `${id} needs ${other}, which is not a topic`).toBe(true);
        expect(other, id).not.toBe(id);
      }
    }
  });

  it('never leads back to where it started', () => {
    const state = new Map<string, 'open' | 'done'>();
    const visit = (id: string, path: string[]): void => {
      if (state.get(id) === 'done') return;
      expect(state.get(id), `a loop: ${[...path, id].join(' → ')}`).not.toBe('open');
      state.set(id, 'open');
      for (const other of links[id]) visit(other, [...path, id]);
      state.set(id, 'done');
    };
    for (const id of Object.keys(links)) visit(id, []);
  });
});
