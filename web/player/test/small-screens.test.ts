// What keeps a small screen readable and steady: the height of the caption, the width of boxes and trees.

import { readFileSync } from 'node:fs';
import { join } from 'node:path';
import { describe, expect, test } from 'vitest';

import { longestNames, NO_NAMES, spreadOf } from '../src/forest';
import { emptyState, apply } from '../src/model';
import { describe as caption, longestCaptions } from '../src/narrate';
import { bucketBox, bucketWords } from '../src/scenes/buckets';
import type { TraceEvent } from '../src/trace';

const golden = (topic: string, input: string): TraceEvent[] =>
  readFileSync(join(__dirname, '..', '..', '..', 'catalog', topic, 'golden', `${input}.jsonl`), 'utf-8')
    .split('\n').filter(Boolean).slice(1).map((row) => JSON.parse(row));

test('the longest captions are the longest of the run', () => {
  const events = golden('dynamic-programming/knuth-plass', 'long-word');
  const [before, after] = [emptyState(), emptyState()];
  const all = events.map((event) => {
    apply(after, event);
    const text = caption(event, before, after);
    apply(before, event);
    return text;
  });
  const longest = longestCaptions(events, 3);
  expect(longest).toHaveLength(3);
  expect(Math.max(...longest.map((text) => text.length))).toBe(Math.max(...all.map((text) => text.length)));
  expect(longestCaptions([])).toEqual([]);
});

describe('the boxes of a hash table', () => {
  test('keep their size for short words', () => {
    expect(bucketBox(2, 8).width).toBeCloseTo(1.34);
    expect(bucketBox('dog: 1'.length, 8).width).toBeCloseTo(1.35, 1);
  });
  test('are as wide as a long word where there is room for it, and only a little wider where there is not', () => {
    const roomy = bucketBox('reducer 0'.length, 2);
    expect(roomy.width).toBeGreaterThan(9 * 0.6 * roomy.text);
    expect(roomy.text).toBeGreaterThan(0.5);
    expect(bucketBox(20, 12).width).toBeLessThanOrEqual(1.34 * 1.5);
  });
  test('are measured by all that a trace writes in them', () => {
    const words = bucketWords([
      { op: 'buckets.new', id: 'a', count: 1, labels: ['one'] },
      { op: 'buckets.put', id: 'a', bucket: 0, key: 7, value: 3 },
      { op: 'buckets.put', id: 'b', bucket: 0, key: 9 },
    ] as unknown as TraceEvent[], 'a');
    expect(words).toEqual(['one', '7: 3']);
  });
});

describe('a tree with long names', () => {
  test('is spread out as far as they need and there is room', () => {
    expect(spreadOf({ ...NO_NAMES, link: 0 }, 15, 9)).toBe(1);
    expect(spreadOf({ ...NO_NAMES, link: 11 }, 15, 9)).toBeGreaterThan(2);
    expect(spreadOf({ ...NO_NAMES, link: 11 }, 15, 1.4)).toBe(1.4);
    expect(spreadOf({ ...NO_NAMES, link: 11 }, 15, 0.8)).toBe(1);
  });
  test('is known by the names its trace gives to nodes and links', () => {
    const strips = golden('game-search/strips-planning', 'sussman-anomaly');
    const id = strips.find((event) => event.op === 'nodes.new')!.id as string;
    expect(longestNames(strips, id).link).toBeGreaterThanOrEqual(9);
  });
});
