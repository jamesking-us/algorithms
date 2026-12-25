// What a preset says of its race has to be true of the race. Every one is run here.

import { readFileSync } from 'node:fs';
import { join } from 'node:path';
import { describe, expect, test } from 'vitest';

import { countTypeScript, recordTypeScript } from '../../player/src/ts-record';
import { inputFor, weigh, type GroupSpec } from '../src/lib/arena';
import { PRESETS, type RacePreset } from '../src/lib/race-presets';

const ROOT = join(__dirname, '..', '..', '..');
const groups: GroupSpec[] = JSON.parse(readFileSync(join(ROOT, 'catalog', 'lab.json'), 'utf-8'));
const sourceOf = (id: string) => readFileSync(join(ROOT, 'impl', 'typescript', 'topics', `${id}.ts`), 'utf-8');
const groupOf = (preset: RacePreset) => groups.find((g) => g.id === preset.group)!;

/** Every contestant's total, by the last part of its id. */
async function totals(preset: RacePreset): Promise<Record<string, number>> {
  const group = groupOf(preset);
  const out: Record<string, number> = {};
  for (const id of preset.who) {
    const { ops, error } = await countTypeScript([inputFor(group, id, preset.size, preset.shape, preset.seed)], sourceOf(id));
    expect(error, id).toBeUndefined();
    out[id.split('/')[1]] = weigh(ops!, group.measures[0]);
  }
  return out;
}

const titled = (start: string) => PRESETS.find((p) => p.title.startsWith(start))!;
const eventsOf = async (preset: RacePreset, id: string) =>
  (await recordTypeScript(id, inputFor(groupOf(preset), id, preset.size, preset.shape, preset.seed), sourceOf(id))).bundle!.events;

test.each(PRESETS)('$title: they finish in the order listed', async (preset) => {
  const group = groupOf(preset);
  expect(group.shapes.map((s) => s.id)).toContain(preset.shape);
  expect(new Set(preset.who).size).toBe(preset.who.length);
  for (const id of preset.who) expect(group.topics).toContain(id);
  expect(preset.who.length).toBeLessThanOrEqual(4);
  const counts = Object.values(await totals(preset));
  for (let k = 1; k < counts.length; k++) expect(counts[k], counts.join(', ')).toBeGreaterThan(counts[k - 1]);
});

describe('what is said of them', () => {
  test('quicksort needs less than half the work of insertion sort and merge sort', async () => {
    const t = await totals(titled('Forty-eight'));
    expect(2 * t.quicksort).toBeLessThan(Math.min(t['insertion-sort'], t['merge-sort']));
  });
  test('insertion sort looks at each value once when they are in order', async () => {
    expect((await totals(titled('Quicksort at its worst')))['insertion-sort']).toBe(31);
  });
  test('the key is the second of 32, and linear search takes two looks', async () => {
    const preset = titled('Linear search beats');
    const { values, target } = inputFor(groupOf(preset), '', preset.size, preset.shape, preset.seed) as { values: number[]; target: number };
    expect(values.indexOf(target)).toBe(1);
    expect((await totals(preset))['linear-search']).toBe(2);
  });
  test('interpolation search guesses too low again and again, with five looks to each of binary search', async () => {
    const preset = titled('Interpolation');
    const t = await totals(preset);
    expect(t['interpolation-search']).toBe(5 * t['binary-search']);
    const { values, target } = inputFor(groupOf(preset), '', preset.size, preset.shape, preset.seed) as { values: number[]; target: number };
    const probes = (await eventsOf(preset, 'searching/interpolation-search')).filter((e) => e.op === 'array.pointer' && e.name === 'probe').map((e) => Number(e.i ?? e.at));
    expect(probes.length).toBeGreaterThan(3);
    for (const probe of probes.slice(0, -1)) expect(probe).toBeLessThan(values.indexOf(target));
  });
  test('the splay tree visits one node for each key after the first', async () => {
    expect((await totals(titled('Keys that arrive in order')))['splay-tree']).toBe(15);
  });
  test('the plain tree is nearly as good on random keys', async () => {
    const t = await totals(titled('Keys that arrive in random'));
    expect(t['binary-search-tree']).toBeLessThan(1.2 * t['red-black-tree']);
  });
  test('naive matching gives up on its first comparison at every place', async () => {
    expect((await totals(titled('Preparation')))['naive-pattern-matching']).toBe(48 - 12 + 1);
  });
  test('Horspool slides by a single place each time at its worst', async () => {
    const preset = titled('Boyer-Moore-Horspool at');
    const places = (await eventsOf(preset, 'strings/boyer-moore-horspool')).filter((e) => e.op === 'text.align').length;
    expect(places).toBe(32 - 8 + 1);
  });
  test('Knuth-Morris-Pratt compares each letter of the text once', async () => {
    const preset = titled('The pattern is everywhere');
    const looks = (await eventsOf(preset, 'strings/knuth-morris-pratt')).filter((e) => e.op === 'text.compare' && e.id === 'text').length;
    expect(looks).toBe(32);
  });
});
