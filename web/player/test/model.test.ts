// The model and narration are checked against every golden trace in the catalog, so a new
// topic is covered the moment its traces are recorded.

import { readdirSync, readFileSync, statSync } from 'node:fs';
import { join } from 'node:path';
import { describe as suite, expect, test } from 'vitest';

import { apply, emptyState, Model, type ArrayState, type GraphState, type GridState } from '../src/model';
import { describe } from '../src/narrate';
import type { TraceEvent } from '../src/trace';

const CATALOG = join(__dirname, '..', '..', '..', 'catalog');

function goldens(dir: string): string[] {
  return readdirSync(dir).flatMap((name) => {
    const path = join(dir, name);
    if (statSync(path).isDirectory()) return goldens(path);
    return path.endsWith('.jsonl') ? [path] : [];
  });
}

function load(path: string): TraceEvent[] {
  return readFileSync(path, 'utf-8').split('\n').filter(Boolean).slice(1).map((line) => JSON.parse(line));
}

const all = goldens(CATALOG);

test('the catalog has golden traces', () => {
  expect(all.length).toBeGreaterThan(0);
});

suite.each(all.map((path) => [path.slice(CATALOG.length + 1), path]))('%s', (_name, path) => {
  const events = load(path);
  const model = new Model(events);

  test('random access matches stepping forward', () => {
    const sequential = new Model(events);
    const snapshots = Array.from({ length: events.length + 1 }, (_, k) => structuredClone(sequential.stateAt(k)));
    const order = [events.length, 0, Math.floor(events.length / 2), 1, events.length - 1, 70, 3, 200, 65, 64, 63];
    for (const step of order.filter((k) => k >= 0 && k <= events.length)) {
      expect(model.stateAt(step)).toEqual(snapshots[step]);
    }
  });

  test('every event has a caption', () => {
    const walker = new Model(events);
    let before = structuredClone(walker.stateAt(0));
    events.forEach((event, k) => {
      const after = walker.stateAt(k + 1);
      const caption = describe(event, before, after);
      expect(caption, `event ${k}: ${event.op}`).toBeTruthy();
      expect(caption, `event ${k}: ${event.op}`).not.toMatch(/undefined|NaN|\[object/);
      before = structuredClone(after);
    });
  });

  test('the call stack is balanced', () => {
    expect(model.stateAt(events.length).stack).toEqual([]);
  });
});

test('quicksort leaves the array sorted with every position final', () => {
  const events = load(join(CATALOG, 'sorting', 'quicksort', 'golden', 'random-16.jsonl'));
  const final = new Model(events).stateAt(events.length);
  const a = final.structures.a as ArrayState;
  const values = a.items.map((item) => item.value);
  expect(values).toEqual([...values].sort((x, y) => x - y));
  expect(a.marks.every((mark) => mark === 'done')).toBe(true);
  expect(new Set(a.items.map((item) => item.key)).size).toBe(values.length);
});

suite('heap layout', () => {
  test('counts the elements in the tree from the range named heap', () => {
    const state = emptyState();
    const step = (event: Record<string, unknown>) => apply(state, event as unknown as TraceEvent);
    step({ op: 'array.new', id: 'a', values: [5, 3, 4, 1], layout: 'heap' });
    const a = state.structures.a as ArrayState;
    expect([a.layout, a.heap]).toEqual(['heap', 4]);
    step({ op: 'array.range', id: 'a', name: 'heap', lo: 0, hi: 1 });
    expect(a.heap).toBe(2);
    step({ op: 'array.range', id: 'a', name: 'other', lo: 0, hi: 3 });
    expect(a.heap).toBe(2);
    step({ op: 'array.range', id: 'a', name: 'heap', lo: 0, hi: -1 });
    expect(a.heap).toBe(0);
  });

  test('is a row of bars unless the trace says otherwise', () => {
    const state = emptyState();
    apply(state, { op: 'array.new', id: 'a', values: [1, 2] } as unknown as TraceEvent);
    expect((state.structures.a as ArrayState).layout).toBe('bars');
  });
});

suite('array extent', () => {
  test('starts as the whole array and follows the trace', () => {
    const state = emptyState();
    const step = (event: Record<string, unknown>) => apply(state, event as unknown as TraceEvent);
    step({ op: 'array.new', id: 'a', values: [0, 0, 0, 0] });
    const a = state.structures.a as ArrayState;
    expect([a.size, a.capacity]).toEqual([4, 4]);
    step({ op: 'array.extent', id: 'a', size: 1, capacity: 2 });
    expect([a.size, a.capacity]).toEqual([1, 2]);
    expect(describe({ op: 'array.extent', id: 'a', size: 1, capacity: 2 }, state, state)).toBe('A uses 1 of its 2 slots');
    expect(describe({ op: 'array.extent', id: 'a', size: 0, capacity: 0 }, state, state)).toBe('A has no storage');
  });
});

suite('graph edge weights', () => {
  test('change after creation and can carry text', () => {
    const state = emptyState();
    const step = (event: Record<string, unknown>) => apply(state, event as unknown as TraceEvent);
    step({ op: 'graph.new', id: 'g', directed: false, nodes: [{ label: 'A' }, { label: 'B' }], edges: [[0, 1, 1]] });
    const g = state.structures.g as GraphState;
    expect(g.weighted).toBe(false);
    const change = { op: 'graph.weight', id: 'g', u: 1, v: 0, weight: 5 };
    step(change);
    expect([g.edges[0].weight, g.weighted]).toEqual([5, true]);
    expect(describe(change as unknown as TraceEvent, state, state)).toBe('Set the weight of edge B – A to 5');
    const label = { op: 'graph.label', id: 'g', u: 0, v: 1, text: '2/5' };
    step(label);
    expect(g.edges[0].text).toBe('2/5');
    expect(describe(label as unknown as TraceEvent, state, state)).toBe('Label edge A – B 2/5');
    step({ ...label, text: null });
    expect(g.edges[0].text).toBe(null);
  });
});

suite('legend', () => {
  test('renames a mark state in captions', () => {
    const state = emptyState();
    const step = (event: Record<string, unknown>) => apply(state, event as unknown as TraceEvent);
    step({ op: 'legend', state: 'done', name: 'Alive' });
    step({ op: 'grid.new', id: 'board', rows: 2, cols: 2, walls: [], values: null });
    const mark = { op: 'grid.mark', id: 'board', r: 1, c: 0, state: 'done' };
    step(mark);
    expect(describe(mark as unknown as TraceEvent, state, state)).toBe('Cell (1, 0): alive');
  });
});

suite('table cells', () => {
  test('show real numbers briefly', async () => {
    const { cellNumber } = await import('../src/scenes/grid');
    expect([0.03875, 0.7784, 4.5, 12.345, 153.6, -0.25, 7].map(cellNumber)).toEqual(['.039', '.78', '4.5', '12.3', '154', '-.25', '7']);
    expect([0.000081, -4.1e-10, 3.4e-7, 0.0099].map(cellNumber)).toEqual(['8e-5', '-4e-10', '3e-7', '1e-2']);
  });
});

suite('bucket labels', () => {
  test('name the buckets in captions until a resize', () => {
    const state = emptyState();
    const step = (event: Record<string, unknown>) => apply(state, event as unknown as TraceEvent);
    step({ op: 'buckets.new', id: 'holes', count: 3, labels: ['-1', '0', '1'] });
    const put = { op: 'buckets.put', id: 'holes', bucket: 2, key: 1, value: null };
    step(put);
    expect(describe(put as unknown as TraceEvent, state, state)).toBe('Put 1 in bucket 1');
    step({ op: 'buckets.resize', id: 'holes', count: 2 });
    expect(describe({ op: 'buckets.probe', id: 'holes', bucket: 1 } as unknown as TraceEvent, state, state)).toBe('Go to bucket 1');
  });
});

suite('table cells that hold text', () => {
  test('show the text and count a write', () => {
    const state = emptyState();
    const events = [
      { op: 'grid.new', id: 'd', rows: 1, cols: 2, walls: [], values: [[0, null]], row_labels: ['A'], col_labels: ['A', 'B'] },
      { op: 'grid.text', id: 'd', r: 0, c: 1, text: '∞' },
    ] as unknown as TraceEvent[];
    let before = structuredClone(state);
    for (const e of events) {
      before = structuredClone(state);
      apply(state, e);
    }
    const g = state.structures.d as GridState;
    expect(g.values).toEqual([0, '∞']);
    expect(state.counters.writes).toBe(1);
    expect(describe(events[1], before, state)).toBe('Set d[B] to ∞');
  });
});

suite('tables that grow', () => {
  test('add an empty row with its label', () => {
    const state = emptyState();
    const events = [
      { op: 'grid.new', id: 'log', rows: 0, cols: 2, walls: [], values: null, row_labels: [], col_labels: ['txn', 'page'] },
      { op: 'grid.add_row', id: 'log', label: 'LSN 1' },
      { op: 'grid.set', id: 'log', r: 0, c: 1, value: 4 },
      { op: 'grid.add_row', id: 'log', label: 'LSN 2' },
    ] as unknown as TraceEvent[];
    const captions: string[] = [];
    for (const e of events) {
      const before = structuredClone(state);
      apply(state, e);
      captions.push(describe(e, before, state));
    }
    const g = state.structures.log as GridState;
    expect([g.rows, g.cols]).toEqual([2, 2]);
    expect(g.values).toEqual([null, 4, null, null]);
    expect(g.marks).toEqual([null, null, null, null]);
    expect(g.rowLabels).toEqual(['LSN 1', 'LSN 2']);
    expect(captions[0]).toBe('Start log as an empty table of 2 columns');
    expect(captions[1]).toBe('Add row LSN 1 to log');
    expect(captions[3]).toBe('Add row LSN 2 to log');
  });

  test('number rows that have no labels', () => {
    const state = emptyState();
    apply(state, { op: 'grid.new', id: 'g', rows: 1, cols: 1, walls: [], values: null, row_labels: null, col_labels: null } as unknown as TraceEvent);
    const before = structuredClone(state);
    const e = { op: 'grid.add_row', id: 'g', label: null } as unknown as TraceEvent;
    apply(state, e);
    expect((state.structures.g as GridState).rowLabels).toBeNull();
    expect(describe(e, before, state)).toBe('Add row 1 to g');
  });
});
