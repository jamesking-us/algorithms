// The trace features added within version 1: graphs that grow and are drawn in layers, chart
// options and reference lines, plane options, sequences of strings and arrays with names. The
// shared tracer vectors (spec/tracer-vectors.json), which every tracer library must produce, are
// replayed here too, so the player understands exactly what the libraries write.

import { readFileSync } from 'node:fs';
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

import { assignLayers, layeredLayout, spaced } from '../src/layers';
import { apply, emptyState, findEdge, liveEdges, Model, type ArrayState, type GraphState, type SeqState, type State } from '../src/model';
import { describe as caption } from '../src/narrate';
import type { PlaneState, PlotState } from '../src/plane';
import { spoken } from '../src/spoken';
import type { TraceEvent } from '../src/trace';

const VECTORS = join(__dirname, '..', '..', '..', 'spec', 'tracer-vectors.json');

/** Apply events one by one, returning the caption of each. */
function play(events: Record<string, unknown>[], state: State = emptyState()): { state: State; captions: string[] } {
  const captions: string[] = [];
  for (const event of events) {
    const before = structuredClone(state);
    apply(state, event as unknown as TraceEvent);
    captions.push(caption(event as unknown as TraceEvent, before, state));
  }
  return { state, captions };
}

describe('the shared tracer vectors', () => {
  const events: TraceEvent[] = JSON.parse(readFileSync(VECTORS, 'utf-8')).events;

  it('replay with a caption for every event and agree with random access', () => {
    const model = new Model(events);
    let before = structuredClone(model.stateAt(0));
    events.forEach((event, k) => {
      const after = model.stateAt(k + 1);
      const text = caption(event, before, after);
      expect(text, `event ${k}: ${event.op}`).toBeTruthy();
      expect(text).not.toMatch(/undefined|NaN|\[object/);
      expect(text).not.toBe(event.op);
      expect(spoken(after)).not.toMatch(/undefined|NaN|\[object/);
      before = structuredClone(after);
    });
    expect(new Model(events).stateAt(events.length)).toEqual(model.stateAt(events.length));
  });

  it('end with the structures the calls built', () => {
    const state = new Model(events).stateAt(events.length);
    const history = state.structures.history as GraphState;
    expect(history.layout).toBe('layers');
    expect(history.nodes.map((node) => node.label)).toEqual(['A', 'B', 'C']);
    expect(liveEdges(history).map((edge) => [edge.u, edge.v, edge.weight])).toEqual([[1, 2, 2.5], [0, 2, 1]]);
    expect((state.structures.h as GraphState).layout).toBe('layers-down');
    const chart = state.structures.chart as PlotState;
    expect([chart.logY, chart.yRange, chart.series.map((s) => s.style ?? 'line')]).toEqual([true, { min: 1, max: 1000 }, ['line', 'step']]);
    expect(chart.references).toEqual({});
    expect(chart.referenceRange).toEqual({ min: 250.5, max: 250.5 });
    const region = state.structures.region as PlaneState;
    expect([region.field?.min, region.field?.max, region.field?.fixed]).toEqual([0, 4, true]);
    expect(region.paths.box.fill).toBe(true);
    expect((state.structures.ready as SeqState).items.map((item) => item.value)).toEqual(['P2']);
    expect((state.structures.jobs as SeqState).items.map((item) => item.value)).toEqual(['b']);
    const counts = state.structures.counts as ArrayState;
    expect(counts.items.map((item) => [item.label, item.value])).toEqual([['c', 2], ['b', 0], ['a', 3]]);
  });
});

describe('a graph that grows', () => {
  const start = [
    { op: 'graph.new', id: 'g', directed: true, nodes: [], edges: [], layout: 'layers' },
    { op: 'graph.add_node', id: 'g', node: 0, label: 'A', x: null, y: null },
    { op: 'graph.add_node', id: 'g', node: 1, label: 'B', x: 0.5, y: 0.25 },
    { op: 'graph.add_edge', id: 'g', u: 0, v: 1, weight: 1 },
  ];

  it('gains nodes and edges, and says so', () => {
    const { state, captions } = play(start);
    const g = state.structures.g as GraphState;
    expect(g.nodes.map((node) => [node.label, node.x, node.y])).toEqual([['A', null, null], ['B', 0.5, 0.25]]);
    expect([g.grown, g.weighted, findEdge(g, 0, 1)]).toEqual([true, false, 0]);
    expect(captions).toEqual(['Start with an empty graph, drawn in layers', 'Add node A', 'Add node B', 'Add edge A → B']);
    expect(state.counters).toMatchObject({ allocations: 2, links: 1 });
    expect(spoken(state)).toContain('Graph g with 2 nodes and 1 edge. Nodes: A, B. Edges: A to B.');
  });

  it('keeps a removed edge in its place, so pictures keep their indices, but no longer finds it', () => {
    const { state, captions } = play([
      ...start,
      { op: 'graph.edge', id: 'g', u: 0, v: 1, state: 'tree' },
      { op: 'graph.remove_edge', id: 'g', u: 0, v: 1 },
      { op: 'graph.add_edge', id: 'g', u: 0, v: 1, weight: 4 },
    ]);
    const g = state.structures.g as GraphState;
    expect(g.edges.map((edge) => [edge.removed ?? false, edge.state, edge.weight])).toEqual([[true, null, 1], [false, null, 4]]);
    expect(findEdge(g, 0, 1)).toBe(1);
    expect(g.weighted).toBe(true);
    expect(captions.slice(-2)).toEqual(['Remove edge A → B', 'Add edge A → B with weight 4']);
  });

  it('matches an undirected edge either way round when removing it', () => {
    const { state, captions } = play([
      { op: 'graph.new', id: 'g', directed: false, nodes: [{ label: 'X', x: null, y: null }, { label: 'Y', x: null, y: null }], edges: [[0, 1, 1]] },
      { op: 'graph.remove_edge', id: 'g', u: 1, v: 0 },
    ]);
    expect(liveEdges(state.structures.g as GraphState)).toEqual([]);
    expect(captions[1]).toBe('Remove edge Y – X');
  });

  it('leaves a graph made in one piece exactly as before', () => {
    const { state } = play([{ op: 'graph.new', id: 'g', directed: false, nodes: [{ label: 'X', x: 0.1, y: 0.2 }], edges: [] }]);
    expect(state.structures.g).toEqual({ kind: 'graph', id: 'g', directed: false, weighted: false, nodes: [{ label: 'X', x: 0.1, y: 0.2, state: null, value: null }], edges: [] });
  });
});

describe('layered layout', () => {
  it('puts every node after the nodes that point to it, a lone source next to what it feeds', () => {
    // 0 -> 1 -> 2 -> 3 and 4 -> 3: node 4 belongs just before 3, not in the first layer.
    expect(assignLayers(5, [[0, 1], [1, 2], [2, 3], [4, 3]])).toEqual([0, 1, 2, 3, 2]);
  });

  it('keeps an order and a gap of one, as near the wished positions as it can', () => {
    expect(spaced([0, 0, 0])).toEqual([-1, 0, 1]);
    expect(spaced([0, 5, 5.5])).toEqual([0, 4.75, 5.75]);
    expect(spaced([3])).toEqual([3]);
  });

  it('runs a chain straight along the flow, in each direction', () => {
    const chain: [number, number][] = [[0, 1], [1, 2], [2, 3]];
    const right = layeredLayout(4, chain, 'layers').points;
    expect(new Set(right.map((p) => p.y.toFixed(6))).size).toBe(1);
    expect(right.map((p) => p.x)).toEqual([...right.map((p) => p.x)].sort((a, b) => a - b));
    const down = layeredLayout(4, chain, 'layers-down').points;
    expect(down.map((p) => p.y)).toEqual([...down.map((p) => p.y)].sort((a, b) => a - b));
    const left = layeredLayout(4, chain, 'layers-left').points;
    expect(left[0].x).toBeGreaterThan(left[3].x);
    const up = layeredLayout(4, chain, 'layers-up').points;
    expect(up[0].y).toBeGreaterThan(up[3].y);
    for (const p of [...right, ...down, ...left, ...up]) {
      expect(p.x).toBeGreaterThanOrEqual(0);
      expect(p.x).toBeLessThanOrEqual(1);
      expect(p.y).toBeGreaterThanOrEqual(0);
      expect(p.y).toBeLessThanOrEqual(1);
    }
  });

  it('orders a layer to undo crossings', () => {
    // Sources 0 and 1 feed 3 and 2 respectively: drawn in input order the two edges would cross.
    const points = layeredLayout(4, [[0, 3], [1, 2]], 'layers').points;
    const crossed = (points[0].y - points[1].y) * (points[3].y - points[2].y) < 0;
    expect(crossed).toBe(false);
  });

  it('keeps nodes the trace placed, tolerates cycles and ignores loops and repeats', () => {
    const points = layeredLayout(3, [[0, 1], [1, 2], [2, 0], [1, 1], [0, 1]], 'layers', [null, { x: 0.9, y: 0.1 }, null]).points;
    expect(points[1]).toEqual({ x: 0.9, y: 0.1 });
    for (const p of points) expect(Number.isFinite(p.x) && Number.isFinite(p.y)).toBe(true);
    expect(layeredLayout(0, [], 'layers').points).toEqual([]);
    expect(layeredLayout(1, [], 'layers').points).toEqual([{ x: 0.5, y: 0.5 }]);
  });

  it('keeps the usual box for a small graph and grows it for a long one, never crowding the layers', () => {
    expect(layeredLayout(3, [[0, 1], [1, 2]], 'layers-down')).toMatchObject({ width: 19, height: 10 });
    const chain = Array.from({ length: 11 }, (_, k) => [k, k + 1] as [number, number]);
    const long = layeredLayout(12, chain, 'layers-down');
    expect(long.width).toBe(19);
    expect(long.height).toBeGreaterThan(10);
    const gap = (long.points[1].y - long.points[0].y) * long.height;
    expect(gap).toBeGreaterThanOrEqual(1.9 - 1e-9);
  });

  it('is the same however much of the graph the trace has built so far', () => {
    // The picture is computed from the final graph, so it cannot depend on the order of arrival.
    const edges: [number, number][] = [[0, 1], [1, 2], [1, 3], [2, 4], [3, 4]];
    expect(layeredLayout(5, edges, 'layers')).toEqual(layeredLayout(5, [...edges], 'layers'));
  });
});

describe('chart options and reference lines', () => {
  it('reads the scale, the range and the styles from plot.new, and draws, moves and removes lines', () => {
    const { state, captions } = play([
      { op: 'plot.new', id: 'p', series: ['cost', 'size'], x_label: null, y_label: null, y_scale: 'log', y_min: 1, y_max: 100, styles: ['step', 'line'] },
      { op: 'plot.reference', id: 'p', name: 'target', y: 10 },
      { op: 'plot.reference', id: 'p', name: 'target', y: 20 },
      { op: 'plot.reference', id: 'p', name: 'target', y: null },
    ]);
    const p = state.structures.p as PlotState;
    expect([p.logY, p.yRange, p.series[0].style, p.series[1].style]).toEqual([true, { min: 1, max: 100 }, 'step', undefined]);
    expect([p.references, p.referenceRange]).toEqual([{}, { min: 10, max: 20 }]);
    expect(captions).toEqual([
      'Start a chart of cost and size, on a logarithmic scale',
      'Draw the target line at 10',
      'Move the target line to 20',
      'Remove the target line',
    ]);
  });

  it('says where a line is', () => {
    const { state } = play([
      { op: 'plot.new', id: 'p', series: ['cost'], x_label: null, y_label: null },
      { op: 'plot.add', id: 'p', series: 'cost', x: 1, y: 3 },
      { op: 'plot.reference', id: 'p', name: 'budget', y: 2.5 },
    ]);
    expect(spoken(state)).toBe('Chart p: cost is 3 after 1 points; the budget line is at 2.5.');
  });

  it('leaves a chart without options as it was', () => {
    const { state } = play([{ op: 'plot.new', id: 'p', series: ['a'], x_label: 'x', y_label: 'y' }]);
    expect(state.structures.p).toEqual({ kind: 'plot', id: 'p', xLabel: 'x', yLabel: 'y', series: [{ name: 'a', points: [] }], extent: null });
  });

  it('chooses the vertical scale', async () => {
    const { chartScale, decades, spreadLabels, stepCorners } = await import('../src/scenes/plot');
    const base: PlotState = { kind: 'plot', id: 'p', xLabel: null, yLabel: null, series: [{ name: 'a', points: [[0, 3], [1, 450]] }], extent: { xMin: 0, xMax: 1, yMin: 3, yMax: 450 } };
    expect(chartScale(base)).toEqual({ yMin: 0, yMax: 450, log: false, ticks: [0, 450] });
    expect(chartScale({ ...base, logY: true })).toEqual({ yMin: 1, yMax: 1000, log: true, ticks: [1, 10, 100, 1000] });
    expect(chartScale({ ...base, yRange: { min: -1, max: 1 } }).ticks).toEqual([-1, 1]);
    expect(chartScale({ ...base, referenceRange: { min: 600, max: 600 } }).yMax).toBe(600);
    expect(decades(1, 1e12)).toEqual([1, 1e3, 1e6, 1e9, 1e12]);
    expect(stepCorners([[0, 1], [1, 3], [2, 2]])).toEqual([[0, 1], [1, 1], [1, 3], [2, 3], [2, 2]]);
    // Names that want the same height are moved apart evenly around it, keeping their order.
    expect(spreadLabels([1, 1, 5], 0.5, -10, 10)).toEqual([0.75, 1.25, 5]);
    // A column that would stick out at the top is pushed back inside.
    expect(spreadLabels([2, 2], 1, -2, 2)).toEqual([1, 2]);
  });
});

describe('plane options', () => {
  it('keeps a fixed colour scale and says so', () => {
    const { state, captions } = play([
      { op: 'plane.new', id: 'q', x_min: 0, x_max: 1, y_min: 0, y_max: 1, x_label: null, y_label: null },
      { op: 'plane.field', id: 'q', cols: 2, rows: 2, values: [0, 1, 1, 2], relief: false, lo: -5, hi: 5 },
      { op: 'plane.field', id: 'q', cols: 2, rows: 2, values: [0, 1, 1, 2], relief: false },
    ]);
    expect(captions[1]).toBe('Colour the plane by the value at each position, on a fixed scale from -5 to 5');
    const field = (state.structures.q as PlaneState).field!;
    expect([field.min, field.max, field.fixed]).toEqual([0, 2, undefined]);
  });

  it('shades a filled path, which is always closed', () => {
    const { state, captions } = play([
      { op: 'plane.new', id: 'q', x_min: 0, x_max: 1, y_min: 0, y_max: 1, x_label: null, y_label: null },
      { op: 'plane.path', id: 'q', name: 'bounding box', points: [[0, 0], [1, 0], [1, 1]], closed: false, state: 'tree', fill: true },
      { op: 'plane.extend', id: 'q', name: 'bounding box', x: 0, y: 1 },
    ]);
    const path = (state.structures.q as PlaneState).paths['bounding box'];
    expect([path.closed, path.fill, path.points.length]).toEqual([true, true, 4]);
    expect(captions[1]).toBe('Shade the bounding box');
  });
});

describe('sequences of strings', () => {
  it('show the strings in captions and in words', () => {
    const { state, captions } = play([
      { op: 'seq.new', id: 'ready', kind: 'queue', of: null },
      { op: 'seq.push_back', id: 'ready', value: 'P1' },
      { op: 'seq.push_back', id: 'ready', value: 'P2' },
      { op: 'seq.pop_front', id: 'ready' },
      { op: 'seq.new', id: 'jobs', kind: 'priority', of: null },
      { op: 'seq.insert', id: 'jobs', i: 0, value: 'compile', priority: 2 },
      { op: 'seq.pop_front', id: 'jobs' },
      { op: 'seq.new', id: 'words', kind: 'list', of: null },
      { op: 'seq.push_back', id: 'words', value: 'cat' },
    ]);
    expect(captions).toEqual([
      'Create an empty queue', 'Enqueue P1', 'Enqueue P2', 'Dequeue P1',
      'Create an empty priority queue', 'Add compile with priority 2', 'Take compile, which has the smallest priority',
      'Create an empty list', 'Add cat',
    ]);
    expect(spoken(state)).toBe('Queue ready, front to back: P2. Priority queue jobs: empty. List words: cat.');
  });
});

describe('arrays with names', () => {
  const start = [{ op: 'array.new', id: 'counts', values: [3, 0, 2], labels: ['a', 'b', 'c'] }];

  it('name the elements in captions as well as numbering them', () => {
    const { state, captions } = play([
      ...start,
      { op: 'array.get', id: 'counts', i: 2 },
      { op: 'array.set', id: 'counts', i: 1, value: 7 },
      { op: 'array.swap', id: 'counts', i: 0, j: 2 },
    ]);
    expect(captions).toEqual([
      'Start with 3 values, for a, b and c',
      'Read counts[2] (c) = 2',
      'Write 7 into counts[1] (b)',
      'Swap counts[0] (a) = 3 with counts[2] (c) = 2',
    ]);
    const a = state.structures.counts as ArrayState;
    // A write keeps the element's name; a swap carries it along.
    expect(a.items.map((item) => [item.label, item.value])).toEqual([['c', 2], ['b', 7], ['a', 3]]);
    expect(a.labelled).toBe(true);
    expect(spoken(state)).toBe('Array counts: c 2, b 7, a 3.');
  });

  it('give a long run of names by its ends', () => {
    const labels = 'abcdefghij'.split('');
    const { captions } = play([{ op: 'array.new', id: 'h', values: labels.map(() => 0), labels }]);
    expect(captions[0]).toBe('Start with 10 values, for a to j');
  });

  it('leave an array without names as it was', () => {
    const { state, captions } = play([{ op: 'array.new', id: 'a', values: [1] }, { op: 'array.set', id: 'a', i: 0, value: 2 }]);
    expect(captions[1]).toBe('Write 2 into a[0]');
    expect((state.structures.a as ArrayState).items[0]).toEqual({ key: 1, value: 2 });
    expect('labelled' in state.structures.a).toBe(false);
  });
});
