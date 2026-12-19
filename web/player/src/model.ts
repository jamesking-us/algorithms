// Turns a list of trace events into the state of every structure at any step.
//
// State is plain data, so it can be cloned for keyframes and compared in tests. The state
// "at step k" is the result of applying the first k events; step 0 is before anything ran.

import { applyNet, emptyNet, type NetState } from './net';
import { applyPegs, emptyPegs, type PegsState } from './pegs';
import { applyText, emptyText, type TextState } from './text';
import { applyNodes, emptyNodes, type NodesState } from './nodes';
import { applyPlane, applyPlot, emptyPlane, emptyPlot, type PlaneState, type PlotState } from './plane';
import type { TraceEvent } from './trace';

export type { LinkedNode, NodesState } from './nodes';
export type { PlaneState, PlotState } from './plane';
export type { NetState } from './net';
export type { PegsState } from './pegs';
export type { TextState } from './text';

export interface Item {
  /** Stable identity, so a value can be followed as it moves between positions. */
  key: number;
  value: number;
  /** Set for items in a priority queue. */
  priority?: number | null;
  /** An array element's name, given with `array.new`. It travels with the element when it is swapped. */
  label?: string;
}

/** An item in a queue, stack or list: a number, or a short string such as a name or an operator. */
export interface SeqItem {
  key: number;
  value: number | string;
  priority?: number | null;
}

export interface ArrayState {
  kind: 'array';
  id: string;
  items: Item[];
  marks: (string | null)[];
  ranges: Record<string, { lo: number; hi: number }>;
  pointers: Record<string, number>;
  /** Smallest and largest value seen so far, for scaling. */
  min: number;
  max: number;
  /** `heap`: also drawn as a complete binary tree, element `i` over `2i+1` and `2i+2`. */
  layout: 'bars' | 'heap';
  /** Heap layout: how many elements, counted from the front, are in the tree. */
  heap: number;
  /** Elements from `size` on are empty slots; elements from `capacity` on do not exist. */
  size: number;
  capacity: number;
  /** Whether the elements carry labels (see `Item.label`), drawn in place of their indices. */
  labelled?: boolean;
}

export interface GraphNode {
  label: string;
  x: number | null;
  y: number | null;
  state: string | null;
  value: number | null;
}

export interface GraphEdge {
  u: number;
  v: number;
  weight: number;
  state: string | null;
  /** Text shown on the edge in place of its weight, such as a flow "3/5". */
  text: string | null;
  /**
   * Set once `graph.remove_edge` takes the edge away. Edges are never deleted from the list, so an
   * edge keeps its index (and its picture) for the whole trace; one added again is a new entry.
   */
  removed?: boolean;
}

/** How a graph is laid out when its nodes do not all carry positions: the way its edges point, in layers. */
export type GraphLayout = 'layers' | 'layers-down' | 'layers-left' | 'layers-up';

export interface GraphState {
  kind: 'graph';
  id: string;
  directed: boolean;
  weighted: boolean;
  nodes: GraphNode[];
  edges: GraphEdge[];
  /** Set by `graph.new` for a graph drawn in layers. */
  layout?: GraphLayout;
  /** Whether nodes or edges were added after `graph.new`. */
  grown?: boolean;
}

export const GRAPH_LAYOUTS: readonly GraphLayout[] = ['layers', 'layers-down', 'layers-left', 'layers-up'];

export interface GridState {
  kind: 'grid';
  id: string;
  rows: number;
  cols: number;
  /** Row-major, one entry per cell. */
  walls: boolean[];
  /** A number, a short text such as "∞" or "T" set with `grid.text`, or null for an empty cell. */
  values: (number | string | null)[];
  marks: (string | null)[];
  rowLabels: string[] | null;
  colLabels: string[] | null;
}

export interface SeqState {
  kind: 'seq';
  id: string;
  seqKind: 'queue' | 'stack' | 'priority' | 'list';
  /** Id of the graph or grid whose nodes or cells the values refer to, if any. */
  of: string | null;
  items: SeqItem[];
}

export interface BucketEntry {
  /** Stable identity, so an entry can be followed while others around it change. */
  uid: number;
  key: number;
  value: number | null;
  label: string | null;
}

export interface BucketsState {
  kind: 'buckets';
  id: string;
  buckets: { state: string | null; entries: BucketEntry[] }[];
  /** What each bucket's header says, when the trace names them; otherwise they are numbered. */
  labels: string[] | null;
  /** The most buckets and the longest chain there have been so far. */
  extent: { count: number; depth: number };
}

export type Structure =
  | ArrayState | BucketsState | GraphState | GridState | NetState | NodesState | PegsState | PlaneState | PlotState | SeqState
  | TextState;

export interface Frame {
  name: string;
  args: Record<string, unknown>;
}

export interface State {
  /** Structure ids in the order they were created. */
  order: string[];
  structures: Record<string, Structure>;
  vars: { name: string; value: unknown }[];
  stack: Frame[];
  counters: Record<string, number>;
  nextKey: number;
  /** Names the trace gives mark states in place of the usual ones, e.g. done -> Alive. */
  legend: Record<string, string>;
}

/** Counter names, in display order. */
export const COUNTER_LABELS: Record<string, string> = {
  comparisons: 'Comparisons',
  swaps: 'Swaps',
  reads: 'Reads',
  writes: 'Writes',
  inspections: 'Edges examined',
  cells: 'Cells examined',
  probes: 'Buckets examined',
  evaluations: 'Evaluations',
  shifts: 'Shifts',
  moves: 'Moves',
  allocations: 'Nodes created',
  links: 'Links changed',
  frees: 'Nodes freed',
  pushes: 'Pushes',
  pops: 'Pops',
  calls: 'Calls',
};

export function emptyState(): State {
  return { order: [], structures: {}, vars: [], stack: [], counters: {}, nextKey: 1, legend: {} };
}

/** Index of the edge u-v in a graph, or -1. Undirected edges match either way round. Removed edges never match. */
export function findEdge(g: GraphState, u: number, v: number): number {
  for (let k = 0; k < g.edges.length; k++) {
    const e = g.edges[k];
    if (e.removed) continue;
    if ((e.u === u && e.v === v) || (!g.directed && e.u === v && e.v === u)) return k;
  }
  return -1;
}

/** The edges a graph has now, without those removed. */
export function liveEdges(g: GraphState): GraphEdge[] {
  return g.edges.filter((edge) => !edge.removed);
}

function count(state: State, name: string): void {
  state.counters[name] = (state.counters[name] ?? 0) + 1;
}

/** Apply one event to a state, in place. Unknown events are ignored, as the spec requires. */
export function apply(state: State, e: TraceEvent): void {
  const s = e.id !== undefined ? state.structures[e.id] : undefined;
  switch (e.op) {
    case 'legend':
      state.legend[e.state] = String(e.name);
      break;
    case 'array.new': {
      const values: number[] = e.values;
      const labels: unknown[] | null = Array.isArray(e.labels) ? e.labels : null;
      state.order.push(e.id);
      state.structures[e.id] = {
        kind: 'array',
        id: e.id,
        items: values.map((value, k) => (labels ? { key: state.nextKey++, value, label: String(labels[k] ?? '') } : { key: state.nextKey++, value })),
        marks: values.map(() => null),
        ranges: {},
        pointers: {},
        min: values.length ? Math.min(...values) : 0,
        max: values.length ? Math.max(...values) : 0,
        layout: e.layout === 'heap' ? 'heap' : 'bars',
        heap: values.length,
        size: values.length,
        capacity: values.length,
        ...(labels ? { labelled: true } : {}),
      };
      break;
    }
    case 'array.get':
      count(state, 'reads');
      break;
    case 'array.compare':
      count(state, 'comparisons');
      break;
    case 'array.set':
      // Writing into the first empty slot fills it.
      if (s?.kind === 'array' && e.i === s.size && e.i < s.capacity) s.size = e.i + 1;
      if (s?.kind === 'array') {
        const old = s.items[e.i];
        s.items[e.i] = old?.label === undefined ? { key: old.key, value: e.value } : { key: old.key, value: e.value, label: old.label };
        s.min = Math.min(s.min, e.value);
        s.max = Math.max(s.max, e.value);
        count(state, 'writes');
      }
      break;
    case 'array.swap':
      if (s?.kind === 'array') {
        [s.items[e.i], s.items[e.j]] = [s.items[e.j], s.items[e.i]];
        count(state, 'swaps');
      }
      break;
    case 'array.mark':
      if (s?.kind === 'array') s.marks[e.i] = e.state === 'idle' ? null : e.state;
      break;
    case 'array.range':
      if (s?.kind === 'array') {
        if (e.lo > e.hi) delete s.ranges[e.name];
        else s.ranges[e.name] = { lo: e.lo, hi: e.hi };
        if (e.name === 'heap') s.heap = e.lo > e.hi ? 0 : e.hi + 1;
      }
      break;
    case 'array.extent':
      if (s?.kind === 'array') {
        s.size = e.size;
        s.capacity = e.capacity;
      }
      break;
    case 'array.pointer':
      if (s?.kind === 'array') {
        if (e.i < 0) delete s.pointers[e.name];
        else s.pointers[e.name] = e.i;
      }
      break;

    case 'graph.new': {
      const edges: [number, number, number][] = e.edges;
      state.order.push(e.id);
      state.structures[e.id] = {
        kind: 'graph',
        id: e.id,
        directed: !!e.directed,
        weighted: edges.some((edge) => edge[2] !== 1),
        nodes: e.nodes.map((n: { label: string; x: number | null; y: number | null }) => ({
          label: String(n.label),
          x: n.x ?? null,
          y: n.y ?? null,
          state: null,
          value: null,
        })),
        edges: edges.map(([u, v, weight]) => ({ u, v, weight, state: null, text: null })),
        ...((GRAPH_LAYOUTS as readonly string[]).includes(e.layout) ? { layout: e.layout as GraphLayout } : {}),
      };
      break;
    }
    case 'graph.add_node':
      if (s?.kind === 'graph') {
        s.nodes.push({ label: String(e.label), x: e.x ?? null, y: e.y ?? null, state: null, value: null });
        s.grown = true;
        count(state, 'allocations');
      }
      break;
    case 'graph.add_edge':
      if (s?.kind === 'graph') {
        const weight = e.weight ?? 1;
        s.edges.push({ u: e.u, v: e.v, weight, state: null, text: null });
        if (weight !== 1) s.weighted = true;
        s.grown = true;
        count(state, 'links');
      }
      break;
    case 'graph.remove_edge':
      if (s?.kind === 'graph') {
        const k = findEdge(s, e.u, e.v);
        if (k >= 0) s.edges[k] = { ...s.edges[k], state: null, text: null, removed: true };
        count(state, 'links');
      }
      break;
    case 'graph.inspect':
      count(state, 'inspections');
      break;
    case 'graph.node':
      if (s?.kind === 'graph') s.nodes[e.node].state = e.state === 'idle' ? null : e.state;
      break;
    case 'graph.edge':
      if (s?.kind === 'graph') {
        const k = findEdge(s, e.u, e.v);
        if (k >= 0) s.edges[k].state = e.state === 'idle' ? null : e.state;
      }
      break;
    case 'graph.value':
      if (s?.kind === 'graph') s.nodes[e.node].value = e.value;
      break;
    case 'graph.weight':
      if (s?.kind === 'graph') {
        const k = findEdge(s, e.u, e.v);
        if (k >= 0) s.edges[k].weight = e.weight;
        s.weighted = true;
      }
      break;
    case 'graph.label':
      if (s?.kind === 'graph') {
        const k = findEdge(s, e.u, e.v);
        if (k >= 0) s.edges[k].text = e.text ?? null;
      }
      break;

    case 'grid.new': {
      const count = e.rows * e.cols;
      const walls = new Array<boolean>(count).fill(false);
      for (const [r, c] of e.walls as [number, number][]) walls[r * e.cols + c] = true;
      state.order.push(e.id);
      state.structures[e.id] = {
        kind: 'grid',
        id: e.id,
        rows: e.rows,
        cols: e.cols,
        walls,
        values: e.values ? (e.values as (number | null)[][]).flat() : new Array<number | null>(count).fill(null),
        marks: new Array<string | null>(count).fill(null),
        rowLabels: e.row_labels ?? null,
        colLabels: e.col_labels ?? null,
      };
      break;
    }
    case 'grid.inspect':
      count(state, 'cells');
      break;
    case 'grid.get':
      count(state, 'reads');
      break;
    case 'grid.set':
      if (s?.kind === 'grid') {
        s.values[e.r * s.cols + e.c] = e.value;
        count(state, 'writes');
      }
      break;
    case 'grid.add_row':
      if (s?.kind === 'grid') {
        s.rows += 1;
        s.walls.push(...new Array<boolean>(s.cols).fill(false));
        s.values.push(...new Array<number | null>(s.cols).fill(null));
        s.marks.push(...new Array<string | null>(s.cols).fill(null));
        if (s.rowLabels) s.rowLabels = [...s.rowLabels, String(e.label ?? '')];
      }
      break;
    case 'grid.text':
      if (s?.kind === 'grid') {
        s.values[e.r * s.cols + e.c] = String(e.text);
        count(state, 'writes');
      }
      break;
    case 'grid.mark':
      if (s?.kind === 'grid') s.marks[e.r * s.cols + e.c] = e.state === 'idle' ? null : e.state;
      break;

    case 'buckets.new':
      state.order.push(e.id);
      state.structures[e.id] = {
        kind: 'buckets',
        id: e.id,
        buckets: Array.from({ length: e.count }, () => ({ state: null, entries: [] })),
        labels: Array.isArray(e.labels) ? e.labels.map(String) : null,
        extent: { count: e.count, depth: 1 },
      };
      break;
    case 'buckets.probe':
      count(state, 'probes');
      break;
    case 'buckets.read':
      count(state, 'comparisons');
      break;
    case 'buckets.put':
      if (s?.kind === 'buckets') {
        const entries = s.buckets[e.bucket].entries;
        entries.push({ uid: state.nextKey++, key: e.key, value: e.value ?? null, label: e.label ?? null });
        s.extent.depth = Math.max(s.extent.depth, entries.length);
        count(state, 'writes');
      }
      break;
    case 'buckets.value':
      if (s?.kind === 'buckets') {
        s.buckets[e.bucket].entries[e.i].value = e.value;
        count(state, 'writes');
      }
      break;
    case 'buckets.remove':
      if (s?.kind === 'buckets') s.buckets[e.bucket].entries.splice(e.i, 1);
      break;
    case 'buckets.mark':
      if (s?.kind === 'buckets') s.buckets[e.bucket].state = e.state === 'idle' ? null : e.state;
      break;
    case 'buckets.resize':
      if (s?.kind === 'buckets') {
        s.buckets = Array.from({ length: e.count }, () => ({ state: null, entries: [] }));
        s.labels = null;
        s.extent.count = Math.max(s.extent.count, e.count);
      }
      break;

    case 'nodes.new':
      state.order.push(e.id);
      state.structures[e.id] = emptyNodes(e.id, e.layout);
      break;

    case 'pegs.new':
      state.order.push(e.id);
      state.structures[e.id] = emptyPegs(e);
      break;

    case 'text.new':
      state.order.push(e.id);
      state.structures[e.id] = emptyText(e.id, e.text);
      break;

    case 'plane.new':
      state.order.push(e.id);
      state.structures[e.id] = emptyPlane(e);
      break;
    case 'plot.new':
      state.order.push(e.id);
      state.structures[e.id] = emptyPlot(e);
      break;
    case 'net.new':
      state.order.push(e.id);
      state.structures[e.id] = emptyNet(e);
      break;

    case 'seq.new':
      state.order.push(e.id);
      state.structures[e.id] = { kind: 'seq', id: e.id, seqKind: e.kind, of: e.of ?? null, items: [] };
      break;
    case 'seq.push_back':
      if (s?.kind === 'seq') {
        s.items.push({ key: state.nextKey++, value: e.value });
        count(state, 'pushes');
      }
      break;
    case 'seq.push_front':
      if (s?.kind === 'seq') {
        s.items.unshift({ key: state.nextKey++, value: e.value });
        count(state, 'pushes');
      }
      break;
    case 'seq.pop_back':
      if (s?.kind === 'seq') {
        s.items.pop();
        count(state, 'pops');
      }
      break;
    case 'seq.pop_front':
      if (s?.kind === 'seq') {
        s.items.shift();
        count(state, 'pops');
      }
      break;
    case 'seq.insert':
      if (s?.kind === 'seq') {
        s.items.splice(e.i, 0, { key: state.nextKey++, value: e.value, priority: e.priority ?? null });
        count(state, 'pushes');
      }
      break;
    case 'seq.remove':
      if (s?.kind === 'seq') {
        s.items.splice(e.i, 1);
        count(state, 'pops');
      }
      break;

    default:
      if (s?.kind === 'nodes') {
        const counter = applyNodes(s, e);
        if (counter) count(state, counter);
      } else if (s?.kind === 'plane') {
        const counter = applyPlane(s, e);
        if (counter) count(state, counter);
      } else if (s?.kind === 'plot') {
        applyPlot(s, e);
      } else if (s?.kind === 'net') {
        applyNet(s, e);
      } else if (s?.kind === 'text') {
        const counter = applyText(s, e);
        if (counter) count(state, counter);
      } else if (s?.kind === 'pegs') {
        const counter = applyPegs(s, e);
        if (counter) count(state, counter);
      }
      break;

    case 'var': {
      const k = state.vars.findIndex((v) => v.name === e.name);
      if (e.value === null) {
        if (k >= 0) state.vars.splice(k, 1);
      } else if (k >= 0) {
        state.vars[k].value = e.value;
      } else {
        state.vars.push({ name: e.name, value: e.value });
      }
      break;
    }
    case 'call':
      state.stack.push({ name: e.name, args: e.args ?? {} });
      count(state, 'calls');
      break;
    case 'return':
      state.stack.pop();
      break;
  }
}

/** Random access to the state at any step, using keyframes so scrubbing stays fast. */
export class Model {
  private static readonly KEYFRAME_EVERY = 64;
  private readonly keyframes: State[] = [emptyState()];
  private cursor: { step: number; state: State } = { step: 0, state: emptyState() };

  constructor(readonly events: TraceEvent[]) {
    const state = emptyState();
    for (let k = 0; k < events.length; k++) {
      apply(state, events[k]);
      if ((k + 1) % Model.KEYFRAME_EVERY === 0) this.keyframes.push(structuredClone(state));
    }
  }

  /** Number of steps: one per event. Valid steps are 0..length inclusive. */
  get length(): number {
    return this.events.length;
  }

  /** The state after the first `step` events. Treat the result as read-only. */
  stateAt(step: number): State {
    step = Math.max(0, Math.min(this.length, Math.floor(step)));
    let { step: at, state } = this.cursor;
    if (step < at || step - at > Model.KEYFRAME_EVERY) {
      const frame = Math.floor(step / Model.KEYFRAME_EVERY);
      at = frame * Model.KEYFRAME_EVERY;
      state = structuredClone(this.keyframes[frame]);
    } else if (step > at) {
      state = structuredClone(state);
    }
    for (; at < step; at++) apply(state, this.events[at]);
    this.cursor = { step, state };
    return state;
  }

  /** The event that produced `step` (the last one applied), or null at step 0. */
  eventAt(step: number): TraceEvent | null {
    return step >= 1 && step <= this.length ? this.events[step - 1] : null;
  }
}
