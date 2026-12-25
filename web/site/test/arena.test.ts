// The browser's arena against the lab: the same inputs, so the same counts, from TypeScript here and
// from Python in the built `_lab.json` (made by `tools/algoviz.py lab`, or by an export).

import { readFileSync } from 'node:fs';
import { join } from 'node:path';
import { describe, expect, test } from 'vitest';

import { countTypeScript, recordTypeScript } from '../../player/src/ts-record';
import { goesOn, inputFor, ordinal, standings, stepAt, trialsFor, weigh, workDone, type GroupSpec } from '../src/lib/arena';

const ROOT = join(__dirname, '..', '..', '..');
const groups: GroupSpec[] = JSON.parse(readFileSync(join(ROOT, 'catalog', 'lab.json'), 'utf-8'));
const sourceOf = (id: string) => readFileSync(join(ROOT, 'impl', 'typescript', 'topics', `${id}.ts`), 'utf-8');

interface Lab { id: string; sizes: number[]; series: { topic: string; counts: Record<string, Record<string, number[]>> }[] }
const labs: Lab[] = JSON.parse(readFileSync(join(__dirname, '..', 'public', 'traces', '_lab.json'), 'utf-8')).labs;

describe('the counts are the lab’s', () => {
  // One topic of every group on every shape, and a few more that take extra fields or make choices of their own.
  const topics = ['sorting/insertion-sort', 'sorting/quicksort', 'sorting/timsort', 'searching/interpolation-search', 'trees/treap', 'trees/binary-search-tree', 'strings/rabin-karp', 'strings/boyer-moore'];
  test.each(topics)('%s', async (topic) => {
    const group = groups.find((g) => g.topics.includes(topic))!;
    const lab = labs.find((l) => l.id === group.id)!;
    const { counts } = lab.series.find((s) => s.topic === topic)!;
    const source = sourceOf(topic);
    for (const shape of group.shapes) {
      for (const [k, n] of group.sizes.entries()) {
        if (n > 128) continue;
        const { ops, error } = await countTypeScript(trialsFor(group, topic, n, shape.id), source);
        expect(error).toBeUndefined();
        for (const measure of group.measures) {
          // The lab rounds to two places.
          expect(weigh(ops!, measure) / group.trials, `${shape.id}, n = ${n}, ${measure.id}`).toBeCloseTo(counts[shape.id][measure.id][k], 1.9);
        }
      }
    }
  });

  test('every topic of every group runs, and is told apart by its shape', async () => {
    for (const group of groups) {
      for (const topic of group.topics) {
        const { error } = await countTypeScript([inputFor(group, topic, 48, group.shapes[0].id, 1)], sourceOf(topic));
        expect(error, topic).toBeUndefined();
      }
      const made = group.shapes.map((shape) => JSON.stringify(inputFor(group, '', 24, shape.id, 1)));
      expect(new Set(made).size).toBe(group.shapes.length);
    }
  });
});

describe('counting', () => {
  test('gives what a recording holds', async () => {
    const [topic, group] = ['sorting/merge-sort', groups[0]];
    const data = inputFor(group, topic, 24, 'random', 7);
    const { bundle } = await recordTypeScript(topic, data, sourceOf(topic));
    const { ops, events } = await countTypeScript([data], sourceOf(topic));
    expect(events).toBe(bundle!.events.length);
    expect(weigh(ops!, group.measures[0])).toBe(workDone(bundle!.events, group.measures[0]).at(-1));
  });

  test('goes past what can be watched, and says when the code fails', async () => {
    const loop = (body: string) => `export function run(input: { values: number[] }, t: any): void {\n  const a = t.array('a', input.values);\n  ${body}\n}\n`;
    expect((await countTypeScript([{ values: [1] }], loop('for (let k = 0; k < 30000; k++) a.get(0);'))).ops!['array.get']).toBe(30000);
    expect((await countTypeScript([{ values: [1] }], loop('while (true) a.get(0);'))).error).toMatch(/too long/);
    expect((await countTypeScript([{ values: [1] }], loop('a.get(5);'))).error).toMatch(/outside the array/);
  });

  test('measures the lab’s sizes always, and larger ones while they are cheap', () => {
    expect(goesOn(groups[0], 256, 1e9)).toBe(true);
    expect(goesOn(groups[0], 512, 1000)).toBe(true);
    expect(goesOn(groups[0], 512, 1e6)).toBe(false);
    expect(goesOn(groups[0], 8192, 1000)).toBe(false);
  });
});

describe('the clock', () => {
  const events = ['array.new', 'note', 'array.get', 'array.mark', 'var', 'array.swap', 'array.compare', 'note'].map((op) => ({ op }));
  const measure = { ops: { 'array.get': 1, 'array.compare': 1, 'array.swap': 1 } };
  const work = workDone(events, measure);

  test('annotations cost nothing', () => {
    expect(work).toEqual([0, 0, 0, 1, 1, 1, 2, 3, 3]);
  });
  test('a lane shows the last step it reaches with the work done so far', () => {
    expect([0, 1, 2, 3].map((clock) => stepAt(work, clock))).toEqual([2, 5, 6, 8]);
    expect(stepAt(work, 1.7)).toBe(5);
    expect(stepAt(work, 99)).toBe(events.length);
    expect(stepAt([0], 5)).toBe(0);
  });
  test('an operation that weighs two takes two ticks', () => {
    const heavy = workDone(events, { ops: { 'array.swap': 2, 'array.get': 1 } });
    expect([1, 2, 3].map((clock) => stepAt(heavy, clock))).toEqual([5, 5, 8]);
  });
});

describe('the leaderboard', () => {
  const places = (totals: number[], clock: number) => standings(totals, clock).map(({ lane, place }) => [lane, place]);
  test('nobody leads before the start', () => {
    expect(places([30, 10, 20], 0)).toEqual([[0, 1], [1, 1], [2, 1]]);
  });
  test('the one with the least work is ahead, and ties share a place', () => {
    expect(places([30, 10, 20, 10], 5)).toEqual([[1, 1], [3, 1], [2, 3], [0, 4]]);
    expect(places([30, 10, 20, 10], 30)).toEqual([[1, 1], [3, 1], [2, 3], [0, 4]]);
  });
  test('a lane finishes at its own total and does no more', () => {
    const rows = standings([30, 10], 12);
    expect(rows[0]).toMatchObject({ lane: 1, finished: true, done: 10 });
    expect(rows[1]).toMatchObject({ lane: 0, finished: false, done: 12 });
  });
  test('ordinals', () => {
    expect([1, 2, 3, 4, 11, 12, 13, 21, 22, 103].map(ordinal)).toEqual(['1st', '2nd', '3rd', '4th', '11th', '12th', '13th', '21st', '22nd', '103rd']);
  });
});
