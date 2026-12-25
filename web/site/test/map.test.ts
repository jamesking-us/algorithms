import { describe, expect, it } from 'vitest';

import { modules, prerequisites, topicGraph, topics } from '../src/lib/catalog';
import { graph, layout, linked, reach, redundant, spread, walk, whatNext, type MapTopic } from '../src/lib/map';

const small: MapTopic[] = ['a/one', 'a/two', 'b/three', 'b/four', 'b/five', 'c/alone'].map((id) => ({ id, title: id, module: id[0] }));
const needs = { 'a/one': [], 'a/two': ['a/one'], 'b/three': ['a/one'], 'b/four': ['a/two', 'b/three'], 'b/five': ['b/four'], 'c/alone': [] };
const toy = graph(small, needs);

describe('the links between topics', () => {
  it('give each topic its depth and what it opens up', () => {
    expect(toy.depth).toEqual({ 'a/one': 0, 'a/two': 1, 'b/three': 1, 'b/four': 2, 'b/five': 3, 'c/alone': 0 });
    expect(toy.after['a/one']).toEqual(['a/two', 'b/three']);
    expect(toy.warnings).toEqual([]);
    expect([...reach(toy.before, 'b/five')]).toEqual([['b/four', 1], ['a/two', 2], ['b/three', 2], ['a/one', 3]]);
  });

  it('take a topic the data does not know as an entry point, with a warning', () => {
    const { 'b/three': _, ...rest } = needs;
    const gap = graph(small, { ...rest, 'z/gone': [], 'c/alone': ['z/gone'] });
    expect(gap.depth['b/three']).toBe(0);
    expect(gap.before['c/alone']).toEqual([]);
    expect(gap.warnings.length).toBe(3);
  });

  it('are refused if they go round in a circle', () => {
    expect(() => graph(small, { ...needs, 'a/one': ['b/five'] })).toThrow(/circle/);
  });

  it('show which say nothing new', () => {
    expect(redundant(toy)).toEqual([]);
    expect(redundant(graph(small, { ...needs, 'b/five': ['b/four', 'a/one'] }))).toEqual([['b/five', 'a/one']]);
  });
});

describe('what to watch next', () => {
  it('is an entry point for a new reader, the one that leads furthest first', () => {
    expect(whatNext(toy, [])).toEqual(['a/one']);
  });

  it('is what everything before has been watched for, nearest to the last', () => {
    expect(whatNext(toy, ['a/one'])).toEqual(['a/two', 'b/three']);
    expect(whatNext(toy, ['a/two', 'a/one'])).toEqual(['b/three']);
    expect(whatNext(toy, ['b/three', 'a/two', 'a/one'])).toEqual(['b/four']);
    // A mark for a topic that has left the catalog does no harm.
    expect(whatNext(toy, ['z/gone'])).toEqual(['a/one']);
  });
});

describe('the arrow keys', () => {
  const rows: Record<string, number> = { 'a/one': 1, 'a/two': 0, 'b/three': 2, 'b/four': 1, 'b/five': 1, 'c/alone': 9 };
  const row = (id: string) => rows[id];

  it('follow the links, back the way they came', () => {
    expect(walk(toy, 'b/five', 'left', null, row)).toBe('b/four');
    expect(walk(toy, 'b/four', 'left', 'a/two', row)).toBe('a/two');
    expect(walk(toy, 'b/five', 'right', null, row)).toBeNull();
  });

  it('go through the others at the same end of a link', () => {
    expect(walk(toy, 'a/two', 'down', 'a/one', row)).toBe('b/three');
    expect(walk(toy, 'b/three', 'up', 'b/four', row)).toBe('a/two');
    expect(walk(toy, 'b/three', 'down', 'a/one', row)).toBeNull();
  });
});

describe('the layout', () => {
  const links = topicGraph();
  const map = layout(links);
  const spots = new Map(map.spots.map((spot) => [spot.id, spot]));

  it('places every topic once', () => {
    expect(map.spots.length).toBe(links.ids.length);
    expect(spots.size).toBe(links.ids.length);
    expect(new Set(map.spots.map(({ x, y }) => `${x.toFixed(4)} ${y.toFixed(4)}`)).size).toBe(links.ids.length);
  });

  it('puts what comes before in an earlier column', () => {
    for (const id of links.ids) for (const first of links.before[id]) {
      expect(Math.floor(spots.get(first)!.x), `${first} before ${id}`).toBeLessThan(Math.floor(spots.get(id)!.x));
    }
  });

  it('keeps each module in its own band, a row apart, and the unlinked topics below', () => {
    const bands = new Map(map.bands.map((band) => [band.module, band]));
    const cells = new Map<string, number[]>();
    for (const { id, x, y } of map.spots) {
      expect(x).toBeGreaterThanOrEqual(0);
      expect(x).toBeLessThan(map.columns);
      if (!linked(links, id)) {
        expect(y).toBeGreaterThanOrEqual(map.alone.top);
        expect(y).toBeLessThanOrEqual(map.alone.bottom);
        continue;
      }
      const band = bands.get(links.module[id])!;
      expect(y).toBeGreaterThanOrEqual(band.top - 1e-9);
      expect(y).toBeLessThanOrEqual(band.bottom + 1e-9);
      const cell = `${links.module[id]} ${Math.floor(x)}`;
      cells.set(cell, [...(cells.get(cell) ?? []), y]);
    }
    map.bands.slice(1).forEach((band, k) => expect(band.top).toBeGreaterThan(map.bands[k].bottom));
    for (const [cell, rows] of cells) {
      rows.sort((a, b) => a - b).slice(1).forEach((y, k) => expect(y - rows[k], cell).toBeGreaterThan(1 - 1e-6));
    }
  });

  it('comes out the same each time', () => {
    expect(layout(links)).toEqual(map);
  });

  it('spreads topics about where they want to be', () => {
    expect(spread([5, 5, 5], 0, 10)).toEqual([4, 5, 6]);
    expect(spread([0, 0, 9], 0, 9)).toEqual([0, 1, 9]);
    expect(spread([9, 9, 9], 0, 9)).toEqual([7, 8, 9]);
    expect(spread([], 0, 9)).toEqual([]);
  });

  it('has a place for nothing at all', () => {
    expect(layout(graph([], {})).spots).toEqual([]);
    expect(layout(graph(small.slice(5), {})).spots.length).toBe(1);
  });
});

describe('the data', () => {
  const file = prerequisites();
  const links = topicGraph();
  const planned = new Set(modules().flatMap((module) => module.topics.map(({ id }) => id)));

  it('names only topics that are in the catalog', () => {
    const named = Object.entries(file).flatMap(([id, firsts]) => [id, ...firsts]);
    expect(named.filter((id) => !planned.has(id))).toEqual([]);
  });

  it('has an entry for every topic', () => {
    // A topic without one is an entry point on the map, which is right only by luck. One is on its way in.
    const COMING = ['systems/memory-locality'];
    expect(topics().map(({ id }) => id).filter((id) => !file[id] && !COMING.includes(id))).toEqual([]);
  });

  it('has no circle, no link twice and none that says nothing new', () => {
    // Building the links throws if there is a circle.
    expect(links.ids.length).toBe(topics().length);
    for (const [id, firsts] of Object.entries(file)) expect(new Set(firsts).size, id).toBe(firsts.length);
    expect(redundant(links)).toEqual([]);
  });
});
