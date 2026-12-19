// The picture in words, for people who cannot see the stage: one sentence for each structure, then
// the variables and the call stack. The player keeps this beside the stage for screen readers.

import type { ArrayState, BucketsState, GraphState, GridState, NodesState, PlaneState, SeqState, State, Structure } from './model';
import { formatNumber } from './plane';
import { STATE_NAMES } from './theme';

/** Longer lists are cut here: a listener cannot skim. */
const MOST = 24;

function listed(parts: string[], unit: string): string {
  if (parts.length === 0) return 'empty';
  if (parts.length <= MOST) return parts.join(', ');
  return `${parts.slice(0, MOST).join(', ')} and ${parts.length - MOST} more ${unit}`;
}

/** The trace's own names for mark states (see `legend`), set for the state being described. */
let names: Record<string, string> = {};

function stateName(state: string): string {
  return (names[state] ?? STATE_NAMES[state] ?? state).toLowerCase();
}

function marked(text: string, state: string | null): string {
  return state ? `${text} (${stateName(state)})` : text;
}

function value(v: unknown): string {
  if (typeof v === 'number') return formatNumber(v);
  if (v === null || v === undefined) return 'nothing';
  return typeof v === 'string' ? v : JSON.stringify(v);
}

function array(s: ArrayState): string {
  const items = s.items.slice(0, s.size).map((item, k) => marked(item.label ? `${item.label} ${formatNumber(item.value)}` : formatNumber(item.value), s.marks[k]));
  const pointers = Object.entries(s.pointers).map(([name, at]) => `${name} at position ${at}`);
  return `Array ${s.id}: ${listed(items, 'values')}.${pointers.length ? ` ${pointers.join(', ')}.` : ''}`;
}

function graph(s: GraphState): string {
  const nodes = s.nodes.map((node) => marked(node.value === null ? node.label : `${node.label} = ${formatNumber(node.value)}`, node.state));
  const live = s.edges.filter((edge) => !edge.removed);
  // A graph that was built up as it ran says which edges it has; otherwise only the marked ones matter.
  const edges = live
    .filter((edge) => edge.state || edge.text || s.grown)
    .map((edge) => marked(`${s.nodes[edge.u].label} to ${s.nodes[edge.v].label}${edge.text ? ` (${edge.text})` : ''}`, edge.state));
  if (s.nodes.length === 0) return `Graph ${s.id} is empty.`;
  return `Graph ${s.id} with ${s.nodes.length} ${s.nodes.length === 1 ? 'node' : 'nodes'} and ${live.length} ${live.length === 1 ? 'edge' : 'edges'}. Nodes: ${listed(nodes, 'nodes')}.${
    edges.length ? ` Edges: ${listed(edges, 'edges')}.` : ''
  }`;
}

function grid(s: GridState): string {
  const head = `Grid ${s.id}, ${s.rows} rows by ${s.cols} columns.`;
  const cell = (k: number): string => (s.walls[k] ? 'wall' : marked(s.values[k] === null ? '·' : typeof s.values[k] === 'string' ? (s.values[k] as string) : formatNumber(s.values[k] as number), s.marks[k]));
  if (s.rows * s.cols <= 64) {
    const rows = Array.from({ length: s.rows }, (_, r) => {
      const name = s.rowLabels?.[r]?.trim() ? `Row ${s.rowLabels[r]}` : `Row ${r}`;
      return `${name}: ${Array.from({ length: s.cols }, (_, c) => cell(r * s.cols + c)).join(', ')}.`;
    });
    return `${head} ${rows.join(' ')}`;
  }
  // Too many cells to read out: say how many are in each state instead.
  const tally = new Map<string, number>();
  for (const mark of s.marks) if (mark) tally.set(mark, (tally.get(mark) ?? 0) + 1);
  const walls = s.walls.filter(Boolean).length;
  const parts = [...tally].map(([state, n]) => `${n} ${stateName(state)}`);
  if (walls) parts.push(`${walls} walls`);
  return `${head}${parts.length ? ` Cells: ${parts.join(', ')}.` : ''}`;
}

function seq(s: SeqState, state: State): string {
  const of = s.of ? state.structures[s.of] : undefined;
  const name = (v: number | string): string => {
    if (typeof v === 'string') return v;
    if (of?.kind === 'graph') return of.nodes[v]?.label ?? String(v);
    if (of?.kind === 'grid') return `cell (${Math.floor(v / of.cols)}, ${v % of.cols})`;
    return formatNumber(v);
  };
  const items = s.items.map((item) => (item.priority === null || item.priority === undefined ? name(item.value) : `${name(item.value)} with priority ${formatNumber(item.priority)}`));
  const kind = { queue: 'Queue', stack: 'Stack', priority: 'Priority queue', list: 'List' }[s.seqKind];
  const order = s.seqKind === 'stack' ? ', bottom to top' : s.seqKind === 'queue' ? ', front to back' : '';
  return `${kind} ${s.id}${order}: ${listed(items, 'items')}.`;
}

function nodeName(s: NodesState, id: number | undefined): string {
  const node = s.nodes.find((other) => other.id === id);
  if (!node) return 'nothing';
  return node.keys ? `[${node.keys.join(' ')}]` : (node.label ?? formatNumber(node.value));
}

function nodes(s: NodesState): string {
  if (s.nodes.length === 0) return `${s.layout === 'list' ? 'Linked list' : 'Tree'} ${s.id} is empty.`;
  const pointers = s.pointers.filter((p) => p.node !== null).map((p) => `${p.name} points to ${nodeName(s, p.node!)}`);
  const tail = pointers.length ? ` ${pointers.join(', ')}.` : '';
  if (s.layout === 'list') {
    const order = s.order.map((id) => {
      const node = s.nodes.find((other) => other.id === id);
      return marked(nodeName(s, id), node?.state ?? null);
    });
    return `Linked list ${s.id}, in order: ${listed(order, 'nodes')}.${tail}`;
  }
  const parts = s.nodes.map((node) => {
    const links = Object.entries(node.links).map(([field, to]) => `${/^\d+$/.test(field) ? `child ${field}` : field} ${nodeName(s, to)}`);
    const colour = node.colour ? `${node.colour} ` : '';
    return marked(`${colour}${nodeName(s, node.id)}${links.length ? ` with ${links.join(' and ')}` : ''}`, node.state);
  });
  return `Tree ${s.id} of ${s.nodes.length} nodes: ${listed(parts, 'nodes')}.${tail}`;
}

function buckets(s: BucketsState): string {
  const parts = s.buckets.map((bucket, k) => {
    const entries = bucket.entries.map((entry) => entry.label ?? (entry.value === null ? String(entry.key) : `${entry.key} to ${entry.value}`));
    return `bucket ${s.labels?.[k] ?? k}: ${entries.length ? entries.join(' then ') : 'empty'}`;
  });
  return `Table ${s.id}: ${listed(parts, 'buckets')}.`;
}

function plane(s: PlaneState): string {
  const tally = new Map<string, number>();
  for (const point of s.points) {
    const key = point.state ? stateName(point.state) : point.group !== null ? `in group ${point.group}` : 'unmarked';
    tally.set(key, (tally.get(key) ?? 0) + 1);
  }
  const parts = [...tally].map(([key, n]) => `${n} ${key}`);
  const paths = Object.keys(s.paths).length;
  return `Plane ${s.id} with ${s.points.length} points${parts.length > 1 || (parts.length === 1 && !tally.has('unmarked')) ? `: ${parts.join(', ')}` : ''}${
    paths ? `, and ${paths} ${paths === 1 ? 'line' : 'lines'}` : ''
  }.`;
}

function structure(s: Structure, state: State): string {
  switch (s.kind) {
    case 'array': return array(s);
    case 'graph': return graph(s);
    case 'grid': return grid(s);
    case 'seq': return seq(s, state);
    case 'nodes': return nodes(s);
    case 'buckets': return buckets(s);
    case 'plane': return plane(s);
    case 'text': {
      const pointers = Object.entries(s.pointers).map(([name, at]) => `${name} at position ${at}`);
      return `Text ${s.id}: ${s.chars.join('') || 'empty'}.${pointers.length ? ` ${pointers.join(', ')}.` : ''}`;
    }
    case 'pegs':
      return `Pegs: ${s.names.map((name, k) => `${name} holds ${s.pegs[k].length ? `discs ${s.pegs[k].join(', ')} from the bottom` : 'nothing'}`).join('; ')}.`;
    case 'plot': {
      const series = s.series.filter((one) => one.points.length).map((one) => `${one.name} is ${formatNumber(one.points[one.points.length - 1][1])} after ${one.points.length} points`);
      const lines = Object.entries(s.references ?? {}).map(([name, y]) => `the ${name} line is at ${formatNumber(y)}`);
      const scale = s.logY ? ', on a logarithmic scale' : '';
      return `Chart ${s.id}${scale}${series.length ? `: ${series.join('; ')}` : ''}${lines.length ? `${series.length ? '; ' : ': '}${lines.join('; ')}` : ''}.`;
    }
    case 'net': {
      const out = s.activations[s.layers.length - 1];
      return `Network ${s.id} with layers of ${s.layers.join(', ')} neurons.${out ? ` Output: ${out.map((v) => formatNumber(v)).join(', ')}.` : ''}`;
    }
  }
}

/** Everything on the stage and in the tray, as sentences. */
export function spoken(state: State): string {
  names = state.legend ?? {};
  const parts = state.order.map((id) => state.structures[id]).filter(Boolean).map((s) => structure(s, state));
  if (state.vars.length) parts.push(`Variables: ${state.vars.map((v) => `${v.name} is ${value(v.value)}`).join(', ')}.`);
  if (state.stack.length) {
    const top = state.stack[state.stack.length - 1];
    const args = Object.entries(top.args).map(([name, v]) => `${name} ${value(v)}`).join(', ');
    parts.push(`Call stack ${state.stack.length} deep, in ${top.name}${args ? ` with ${args}` : ''}.`);
  }
  return parts.length ? parts.join(' ') : 'Nothing has been created yet.';
}
