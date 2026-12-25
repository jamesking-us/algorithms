// Plain-language captions for trace events.

import { apply, emptyState, findEdge, type ArrayState, type BucketEntry, type BucketsState, type GraphState, type GridState, type SeqState, type State, type Structure } from './model';
import { findNode, nodeText, type NodesState } from './nodes';
import { layerName, type NetState } from './net';
import { findPoint, formatNumber, type PlaneState, type PlotState } from './plane';
import type { PegsState } from './pegs';
import { quote, type TextState } from './text';
import { STATE_NAMES } from './theme';
import type { TraceEvent } from './trace';

/** An element by its index, and by its name too where the array's elements have names. */
function slot(a: ArrayState, i: number): string {
  const label = a.items[i]?.label;
  return label === undefined || label === '' ? `${a.id}[${i}]` : `${a.id}[${i}] (${label})`;
}

function cell(a: ArrayState, i: number): string {
  return `${slot(a, i)} = ${a.items[i]?.value}`;
}

/** A few names in a sentence: "a, b and c", or "a to z" for a long run. */
function namesList(names: string[]): string {
  if (names.length > 8) return `${names[0]} to ${names[names.length - 1]}`;
  if (names.length < 2) return names.join('');
  return `${names.slice(0, -1).join(', ')} and ${names[names.length - 1]}`;
}

function arrow(g: GraphState): string {
  return g.directed ? '→' : '–';
}

/** What a value in a queue or stack refers to: a node label, a grid cell, or the value itself. */
export function nodeName(state: State, of: string | null, value: number | string): string {
  if (typeof value === 'string') return value;
  const target = of ? state.structures[of] : undefined;
  if (target?.kind === 'graph') return target.nodes[value]?.label ?? String(value);
  if (target?.kind === 'grid') return `(${Math.floor(value / target.cols)}, ${value % target.cols})`;
  return String(value);
}

/** A grid cell by its labels where the grid has them, otherwise by row and column. */
/** Headings name a row or column only if no two are alike and none is blank; otherwise its number does. */
function distinct(labels: string[]): boolean {
  return labels.every((text) => text.trim() !== '') && new Set(labels).size === labels.length;
}

/** Whether the stage has more than one table, so a cell needs its table's name. Set by `describe`. */
let severalGrids = false;

function cellName(g: GridState, r: number, c: number): string {
  if (!g.rowLabels || !g.colLabels) return severalGrids ? `${g.id} cell (${r}, ${c})` : `cell (${r}, ${c})`;
  const row = distinct(g.rowLabels) ? g.rowLabels[r] : r;
  const col = distinct(g.colLabels) ? g.colLabels[c] : c;
  if (g.rows === 1) return `${g.id}[${col}]`;
  return `${g.id}[${row}][${col}]`;
}

const CELL_PHRASES: Record<string, (name: string) => string> = {
  active: (n) => `Work on ${n}`,
  frontier: (n) => `Discover ${n}`,
  visited: (n) => `${n} is finished`,
  done: (n) => `${n} is settled`,
  path: (n) => `${n} is on the path`,
  rejected: (n) => `Rule out ${n}`,
  idle: (n) => `Clear ${n}`,
};

function entryText(entry: BucketEntry | undefined): string {
  if (!entry) return '?';
  const key = entry.label ?? String(entry.key);
  return entry.value === null ? key : `${key}: ${entry.value}`;
}

function formatArgs(args: Record<string, unknown>): string {
  return Object.entries(args)
    .map(([name, value]) => `${name}=${value}`)
    .join(', ');
}

const POINT_PHRASES: Record<string, (name: string, many: boolean) => string> = {
  active: (n) => `Select ${n}`,
  frontier: (n, many) => `${n} ${many ? 'are' : 'is'} new`,
  visited: (n, many) => `${n} ${many ? 'are' : 'is'} finished`,
  done: (n, many) => `${n} ${many ? 'are' : 'is'} settled`,
  path: (n, many) => `${n} ${many ? 'are' : 'is'} the answer`,
  rejected: (n) => `Rule out ${n}`,
  idle: (n) => `Clear ${n}`,
};

function pointName(s: PlaneState, id: number): string {
  const label = findPoint(s, id)?.label;
  return label ?? `point ${id}`;
}

function position(x: number, y: number): string {
  return `(${formatNumber(x)}, ${formatNumber(y)})`;
}

/** A number in a list of several: two decimal places are enough. */
function shortNumber(value: number): string {
  return Number.isInteger(value) ? String(value) : value.toFixed(2);
}

function capital(text: string): string {
  return text.charAt(0).toUpperCase() + text.slice(1);
}

/**
 * A caption that may begin with a name: capitalised, unless it begins with a name the topic chose
 * (a point label such as "l:4", a table such as "dist[2]"), which is kept exactly as written.
 */
function opening(text: string, name: string, chosen: boolean): string {
  return chosen && text.startsWith(name) ? text : capital(text);
}

const NODE_PHRASES: Record<string, (name: string) => string> = {
  active: (n) => `Process ${n}`,
  frontier: (n) => `Discover ${n}`,
  visited: (n) => `${n} is finished`,
  done: (n) => `${n} is settled`,
  path: (n) => `${n} is on the path`,
  rejected: (n) => `Rule out ${n}`,
  idle: (n) => `Clear ${n}`,
};

const ARRAY_PHRASES: Record<string, (what: string) => string> = {
  pivot: (w) => `Choose the pivot: ${w}`,
  done: (w) => `${w} is in its final position`,
  active: (w) => `Look at ${w}`,
  rejected: (w) => `Rule out ${w}`,
  path: (w) => `${w} is part of the answer`,
  idle: (w) => `Clear ${w}`,
};

const TEXT_PHRASES: Record<string, (what: string) => string> = {
  done: (w) => `${w} is settled`,
  active: (w) => `Look at ${w}`,
  rejected: (w) => `Rule out ${w}`,
  path: (w) => `${w} is part of the answer`,
  idle: (w) => `Clear ${w}`,
};

function letter(text: TextState, i: number): string {
  return `${text.id}[${i}] = ${quote(text.chars[i])}`;
}

/** A caption for a mark whose state the trace has renamed with `legend`, e.g. "Cell (2, 3): alive". */
function renamed(state: State, mark: string): ((what: string) => string) | undefined {
  const name = state.legend?.[mark];
  return name ? (what) => `${what}: ${name.toLowerCase()}` : undefined;
}

/** A bucket by its header: the trace's label for it, or its number. */
function bucketName(s: Structure | undefined, k: number): string {
  return (s as BucketsState | undefined)?.labels?.[k] ?? String(k);
}

/**
 * Describe an event. `before` is the state the event was applied to and `after` the result.
 */
export function describe(e: TraceEvent, before: State, after: State): string {
  const s = e.id !== undefined ? after.structures[e.id] : undefined;
  const sBefore = e.id !== undefined ? before.structures[e.id] : undefined;
  severalGrids = after.order.filter((id) => after.structures[id].kind === 'grid').length > 1;
  switch (e.op) {
    case 'note':
      return e.text;
    case 'legend':
      return `Colour key: ${e.name}`;
    case 'var':
      return e.value === null ? `${e.name} is no longer needed` : `${e.name} = ${formatNumber(e.value)}`;
    case 'call':
      return `Call ${e.name}(${formatArgs(e.args ?? {})})`;
    case 'return': {
      const frame = before.stack[before.stack.length - 1];
      return frame ? `Return from ${frame.name}(${formatArgs(frame.args)})` : 'Return';
    }

    case 'array.new':
      if (Array.isArray(e.labels) && e.labels.length > 0) {
        return `Start with ${e.values.length} value${e.values.length === 1 ? '' : 's'}, for ${namesList(e.labels.map(String))}`;
      }
      return `Start with ${e.values.length} value${e.values.length === 1 ? '' : 's'}`;
    case 'array.get':
      return `Read ${cell(s as ArrayState, e.i)}`;
    case 'array.set':
      return `Write ${e.value} into ${slot(s as ArrayState, e.i)}`;
    case 'array.compare': {
      const a = s as ArrayState;
      const [x, y] = [a.items[e.i].value, a.items[e.j].value];
      const verdict = x < y ? 'smaller' : x > y ? 'larger' : 'equal';
      return `Compare ${cell(a, e.i)} with ${cell(a, e.j)}: ${verdict}`;
    }
    case 'array.swap': {
      if (e.i === e.j) return `${e.id}[${e.i}] stays where it is`;
      const a = sBefore as ArrayState;
      return `Swap ${cell(a, e.i)} with ${cell(a, e.j)}`;
    }
    case 'array.mark': {
      const phrase = renamed(after, e.state) ?? ARRAY_PHRASES[e.state];
      return phrase ? phrase(cell(s as ArrayState, e.i)) : `Mark ${e.id}[${e.i}] as ${e.state}`;
    }
    case 'array.range':
      if (e.lo > e.hi) {
        // An empty range that was never there starts something empty; one that was there ends it.
        const had = (sBefore as ArrayState | undefined)?.ranges?.[e.name] !== undefined;
        return had ? `Done with the ${e.name}` : `The ${e.name} is empty`;
      }
      return e.lo === e.hi
        ? `The ${e.name} is the single position ${e.lo}`
        : `The ${e.name} is positions ${e.lo} to ${e.hi}`;
    case 'array.pointer':
      return e.i < 0 ? `Drop pointer ${e.name}` : `Move ${e.name} to position ${e.i}`;
    case 'array.extent': {
      if (e.capacity === 0) return `${capital(e.id)} has no storage`;
      const slots = `${e.capacity} slot${e.capacity === 1 ? '' : 's'}`;
      return e.size === 0 ? `${capital(e.id)} has ${slots}, all empty` : `${capital(e.id)} uses ${e.size} of its ${slots}`;
    }

    case 'pegs.new':
      return `Start with ${e.discs} disc${e.discs === 1 ? '' : 's'} on peg ${e.pegs[0]}`;
    case 'pegs.move': {
      const pegs = s as PegsState;
      const to = pegs.pegs[e.to];
      return `Move disc ${to[to.length - 1]} from ${pegs.names[e.from]} to ${pegs.names[e.to]}`;
    }

    case 'text.new':
      return e.text.length === 0 ? `Start with ${e.id} empty` : `Start with ${e.id}: ${e.text}`;
    case 'text.get':
      return `Read ${letter(s as TextState, e.i)}`;
    case 'text.compare': {
      const a = s as TextState;
      const b = after.structures[e.other] as TextState;
      const same = a.chars[e.i] === b.chars[e.j];
      return `Compare ${letter(a, e.i)} with ${letter(b, e.j)}: ${same ? 'equal' : 'different'}`;
    }
    case 'text.align':
      return `Put ${e.id} under position ${e.offset} of ${e.under}`;
    case 'text.append':
      return `Add ${e.text.length === 1 ? quote(e.text) : `"${e.text}"`} to the end of ${e.id}`;
    case 'text.splice': {
      const t = sBefore as TextState;
      const gone = t.chars.slice(e.i, e.i + e.count).join('');
      const put = (text: string) => (text.length === 1 ? quote(text) : `"${text}"`);
      if (e.count === 0) {
        if (e.i >= t.chars.length) return `Add ${put(e.text)} to the end of ${e.id}`;
        return e.i === 0 ? `Put ${put(e.text)} at the front of ${e.id}` : `Insert ${put(e.text)} at position ${e.i} of ${e.id}`;
      }
      if (e.text === '') {
        if (e.count === t.chars.length) return `Clear ${e.id}`;
        return `Remove ${put(gone)} from ${e.id}`;
      }
      if (e.count === 1 && e.text.length === 1) return `Change ${e.id}[${e.i}] from ${quote(gone)} to ${quote(e.text)}`;
      return `Replace ${put(gone)} with ${put(e.text)} in ${e.id}`;
    }
    case 'text.mark': {
      const phrase = renamed(after, e.state) ?? TEXT_PHRASES[e.state];
      return phrase ? phrase(letter(s as TextState, e.i)) : `Mark ${e.id}[${e.i}] as ${e.state}`;
    }
    case 'text.range':
      if (e.lo > e.hi) return `Done with the ${e.name}`;
      return e.lo === e.hi
        ? `The ${e.name} is the single position ${e.lo} of ${e.id}`
        : `The ${e.name} is positions ${e.lo} to ${e.hi} of ${e.id}`;
    case 'text.pointer':
      return e.i < 0 ? `Drop pointer ${e.name}` : `Move ${e.name} to position ${e.i}`;

    case 'graph.new': {
      const layered = typeof e.layout === 'string' && e.layout.startsWith('layers') ? ', drawn in layers' : '';
      if (e.nodes.length === 0) return `Start with an empty graph${layered}`;
      return `Start with a graph of ${e.nodes.length} nodes and ${e.edges.length} edges${layered}`;
    }
    case 'graph.add_node':
      return `Add node ${e.label}`;
    case 'graph.add_edge': {
      const g = s as GraphState;
      const weight = e.weight !== undefined && e.weight !== 1 ? ` with weight ${formatNumber(e.weight)}` : '';
      return `Add edge ${g.nodes[e.u]?.label} ${arrow(g)} ${g.nodes[e.v]?.label}${weight}`;
    }
    case 'graph.remove_edge': {
      const g = s as GraphState;
      return `Remove edge ${g.nodes[e.u]?.label} ${arrow(g)} ${g.nodes[e.v]?.label}`;
    }
    case 'graph.inspect': {
      const g = s as GraphState;
      const arrow = g.directed ? '→' : '–';
      const weight = g.weighted ? ` (weight ${g.edges[findEdge(g, e.u, e.v)]?.weight})` : '';
      return `Examine edge ${g.nodes[e.u].label} ${arrow} ${g.nodes[e.v].label}${weight}`;
    }
    case 'graph.node': {
      const name = (s as GraphState).nodes[e.node].label;
      const phrase = renamed(after, e.state) ?? NODE_PHRASES[e.state];
      return phrase ? phrase(name) : `Mark ${name} as ${e.state}`;
    }
    case 'graph.edge': {
      const g = s as GraphState;
      const pair = `${g.nodes[e.u].label} – ${g.nodes[e.v].label}`;
      if (e.state === 'tree') return `Reach ${g.nodes[e.v].label} from ${g.nodes[e.u].label}`;
      if (e.state === 'path') return `Edge ${pair} is on the path`;
      if (e.state === 'rejected') return `Rule out edge ${pair}`;
      return `Mark edge ${pair} as ${e.state}`;
    }
    case 'graph.weight': {
      const g = s as GraphState;
      return `Set the weight of edge ${g.nodes[e.u].label} ${g.directed ? '→' : '–'} ${g.nodes[e.v].label} to ${formatNumber(e.weight)}`;
    }
    case 'graph.label': {
      const g = s as GraphState;
      const pair = `${g.nodes[e.u].label} ${g.directed ? '→' : '–'} ${g.nodes[e.v].label}`;
      return e.text === null || e.text === undefined ? `Clear the label on edge ${pair}` : `Label edge ${pair} ${e.text}`;
    }
    case 'graph.value': {
      const name = (s as GraphState).nodes[e.node].label;
      return e.value === null ? `Clear the value at ${name}` : `Set ${name} to ${formatNumber(e.value)}`;
    }

    case 'grid.new':
      if (e.rows === 0) return `Start ${e.id} as an empty table of ${e.cols} columns`;
      return `Start with a grid of ${e.rows} rows and ${e.cols} columns`;
    case 'grid.add_row': {
      const g = s as GridState;
      const row = e.label === null || e.label === undefined ? `row ${g.rows - 1}` : `row ${e.label}`;
      return `Add ${row} to ${g.id}`;
    }
    case 'grid.inspect':
      return `Look at ${cellName(s as GridState, e.r, e.c)}`;
    case 'grid.get': {
      const g = s as GridState;
      const value = g.values[e.r * g.cols + e.c];
      return `Read ${cellName(g, e.r, e.c)} = ${typeof value === 'number' ? formatNumber(value) : (value ?? 'empty')}`;
    }
    case 'grid.set':
      if (e.value === null) return `Clear ${cellName(s as GridState, e.r, e.c)}`;
      return `Set ${cellName(s as GridState, e.r, e.c)} to ${formatNumber(e.value)}`;
    case 'grid.text':
      return `Set ${cellName(s as GridState, e.r, e.c)} to ${e.text}`;
    case 'grid.mark': {
      const name = cellName(s as GridState, e.r, e.c);
      const phrase = renamed(after, e.state) ?? CELL_PHRASES[e.state];
      const text = phrase ? phrase(name) : `Mark ${name} as ${e.state}`;
      return opening(text, name, !name.startsWith('cell ('));
    }

    case 'buckets.new':
      return `Start with ${e.count} empty buckets`;
    case 'buckets.probe':
      return `Go to bucket ${bucketName(s, e.bucket)}`;
    case 'buckets.read':
      return `Compare with ${entryText((s as BucketsState).buckets[e.bucket].entries[e.i])}`;
    case 'buckets.put': {
      const entries = (s as BucketsState).buckets[e.bucket].entries;
      return `Put ${entryText(entries[entries.length - 1])} in bucket ${bucketName(s, e.bucket)}`;
    }
    case 'buckets.value':
      return `Bucket ${bucketName(s, e.bucket)}: the value becomes ${e.value}`;
    case 'buckets.remove':
      return `Remove ${entryText((sBefore as BucketsState).buckets[e.bucket].entries[e.i])} from bucket ${bucketName(s, e.bucket)}`;
    case 'buckets.mark': {
      const name = `bucket ${bucketName(s, e.bucket)}`;
      const phrase = renamed(after, e.state);
      if (phrase) return phrase(name.charAt(0).toUpperCase() + name.slice(1));
      if (e.state === 'rejected') return `Leave a tombstone in ${name}`;
      if (e.state === 'idle') return `Clear ${name}`;
      return `Bucket ${bucketName(s, e.bucket)}: ${(STATE_NAMES[e.state] ?? e.state).toLowerCase()}`;
    }
    case 'buckets.resize':
      return `Replace the table with ${e.count} empty buckets`;

    case 'nodes.new':
      return e.layout === 'tree' ? 'Start with an empty tree' : 'Start with an empty list';
    case 'nodes.add':
      if (Array.isArray(e.keys)) return e.keys.length ? `Create a node holding ${e.keys.join(', ')}` : 'Create an empty node';
      return `Create a node holding ${e.label ?? e.value}`;
    case 'nodes.read': {
      const node = findNode(s as NodesState, e.node);
      if (node?.keys && typeof e.i === 'number') return `Read key ${node.keys[e.i]} in node ${nodeText(node)}`;
      return `Read node ${nodeText(node)}`;
    }
    case 'nodes.keys': {
      const before = nodeText(findNode(sBefore as NodesState, e.node));
      return e.keys.length ? `Node ${before} now holds ${e.keys.join(', ')}` : `Node ${before} is now empty`;
    }
    case 'nodes.children': {
      const name = nodeText(findNode(s as NodesState, e.node));
      const count = (e.children as unknown[]).filter((child) => child !== null).length;
      if (count === 0) return `Node ${name} has no children: it is a leaf`;
      return `Node ${name} points to ${count === 1 ? 'one child' : `${count} children`}`;
    }
    case 'nodes.value': {
      // A node named by its value would otherwise read as "write 18 into node 24".
      const node = findNode(sBefore as NodesState, e.node);
      if (node && !node.keys && node.label == null) return `Change node ${node.value} to ${e.value}`;
      return `Write ${e.value} into node ${nodeText(node)}`;
    }
    case 'nodes.link': {
      const n = s as NodesState;
      const from = nodeText(findNode(n, e.node));
      return e.to === null
        ? `Node ${from}: ${e.field} now points to nothing`
        : `Node ${from}: ${e.field} now points to node ${nodeText(findNode(n, e.to))}`;
    }
    case 'nodes.mark': {
      const name = `node ${nodeText(findNode(s as NodesState, e.node))}`;
      const phrase = renamed(after, e.state) ?? NODE_PHRASES[e.state];
      const text = phrase ? phrase(name) : `Mark ${name} as ${e.state}`;
      return text.charAt(0).toUpperCase() + text.slice(1);
    }
    case 'nodes.note': {
      const name = `node ${nodeText(findNode(s as NodesState, e.node))}`;
      return e.text === '' ? `Clear the note on ${name}` : `Node ${nodeText(findNode(s as NodesState, e.node))}: ${e.text}`;
    }
    case 'nodes.colour': {
      const name = nodeText(findNode(s as NodesState, e.node));
      return e.colour === '' ? `Remove the colour from node ${name}` : `Colour node ${name} ${e.colour}`;
    }
    case 'nodes.pointer':
      return e.node === null
        ? `${e.name} is null: it points to nothing`
        : `${e.name} points to node ${nodeText(findNode(s as NodesState, e.node))}`;
    case 'nodes.drop':
      return `Done with ${e.name}`;
    case 'nodes.free':
      return `Release node ${nodeText(findNode(sBefore as NodesState, e.node))}`;

    case 'plane.new':
      return 'Start with an empty plane';
    case 'plane.field': {
      const scale = typeof e.lo === 'number' && typeof e.hi === 'number' ? `, on a fixed scale from ${formatNumber(e.lo)} to ${formatNumber(e.hi)}` : '';
      return e.relief
        ? `Draw the landscape: the height of the ground is the value at each position${scale}`
        : `Colour the plane by the value at each position${scale}`;
    }
    case 'plane.add':
      return `Add ${pointName(s as PlaneState, e.point)} at ${position(e.x, e.y)}`;
    case 'plane.move':
      return `Move ${pointName(s as PlaneState, e.point)} to ${position(e.x, e.y)}`;
    case 'plane.remove':
      return e.points.length === 1 ? `Remove ${pointName(sBefore as PlaneState, e.points[0])}` : `Remove ${e.points.length} points`;
    case 'plane.mark': {
      const one = e.points.length === 1;
      const name = one ? pointName(s as PlaneState, e.points[0]) : `${e.points.length} points`;
      const phrase = renamed(after, e.state) ?? POINT_PHRASES[e.state];
      const text = phrase ? phrase(name, !one) : `Mark ${name} as ${e.state}`;
      return opening(text, name, one && findPoint(s as PlaneState, e.points[0])?.label != null);
    }
    case 'plane.group':
      return e.group === null
        ? `${capital(pointName(s as PlaneState, e.point))} belongs to no group`
        : `${capital(pointName(s as PlaneState, e.point))} joins group ${e.group + 1}`;
    case 'plane.probe':
      return `Evaluate ${pointName(s as PlaneState, e.point)}`;
    case 'plane.pair':
      return `Look at ${pointName(s as PlaneState, e.a)} and ${pointName(s as PlaneState, e.b)} together`;
    case 'plane.path':
      if (e.points.length === 0) return `Remove ${pathName(e.name)}`;
      return e.fill ? `Shade ${pathName(e.name)}` : `Draw ${pathName(e.name)}`;
    case 'plane.extend':
      return `Extend ${pathName(e.name)} to ${position(e.x, e.y)}`;

    case 'net.new': {
      const layers: number[] = e.layers;
      const hidden = layers.slice(1, -1).map((n) => `${n} hidden`).join(', ');
      return `Build a network: ${layers[0]} inputs, ${hidden ? `${hidden}, ` : ''}${layers[layers.length - 1]} ${layers[layers.length - 1] === 1 ? 'output' : 'outputs'}`;
    }
    case 'net.weights':
      return `Update the weights into ${layerName(s as NetState, e.layer)}`;
    case 'net.activate': {
      const n = s as NetState;
      const values = (e.values as number[]).map(shortNumber).join(', ');
      if (e.layer === 0) return `Feed in the inputs: ${values}`;
      if (e.layer === n.layers.length - 1) return `The network's output: ${values}`;
      return `${capital(layerName(n, e.layer))} computes its outputs: ${values}`;
    }
    case 'net.error': {
      const n = s as NetState;
      const values = (e.values as number[]).map(shortNumber).join(', ');
      return e.layer === n.layers.length - 1
        ? `Error at the output: ${values}`
        : `Pass the error back to ${layerName(n, e.layer)}: ${values}`;
    }
    case 'net.clear':
      return 'Clear the network for the next example';

    case 'plot.new':
      return `Start a chart of ${(e.series as string[]).join(' and ')}${e.y_scale === 'log' ? ', on a logarithmic scale' : ''}`;
    case 'plot.reference': {
      const had = (sBefore as PlotState | undefined)?.references?.[e.name] !== undefined;
      if (typeof e.y !== 'number') return `Remove the ${e.name} line`;
      return `${had ? 'Move' : 'Draw'} the ${e.name} line ${had ? 'to' : 'at'} ${formatNumber(e.y)}`;
    }
    case 'plot.add':
      return `Chart: ${e.series} is ${formatNumber(e.y)}`;

    case 'seq.new':
      return `Create an empty ${e.kind === 'priority' ? 'priority queue' : e.kind}`;
    case 'seq.push_back':
    case 'seq.push_front': {
      const q = s as SeqState;
      const verb = q.seqKind === 'queue' ? 'Enqueue' : q.seqKind === 'stack' ? 'Push' : 'Add';
      return `${verb} ${nodeName(after, q.of, e.value)}`;
    }
    case 'seq.insert': {
      const q = s as SeqState;
      const name = nodeName(after, q.of, e.value);
      return e.priority === null || e.priority === undefined
        ? `Insert ${name} at position ${e.i}`
        : `Add ${name} with priority ${e.priority}`;
    }
    case 'seq.remove': {
      const q = sBefore as SeqState;
      const item = q.items[e.i];
      return `Remove ${item ? nodeName(before, q.of, item.value) : `item ${e.i}`}`;
    }
    case 'seq.pop_back':
    case 'seq.pop_front': {
      const q = sBefore as SeqState;
      const item = e.op === 'seq.pop_back' ? q.items[q.items.length - 1] : q.items[0];
      const name = item ? nodeName(before, q.of, item.value) : '';
      if (q.seqKind === 'priority') return `Take ${name}, which has the smallest priority`;
      const verb = q.seqKind === 'queue' ? 'Dequeue' : q.seqKind === 'stack' ? 'Pop' : 'Remove';
      return `${verb} ${name}`.trim();
    }
  }
  return e.op;
}

/** A path named like a label ("B3", "R1") takes no article; "the hull" and "the RK4 orbit" do. */
export function pathName(name: string): string {
  return /^\S+$/.test(name) && /^[A-Z]|\d/.test(name) ? name : `the ${name}`;
}

/** Past this many steps the captions are not all written out just to find the longest. */
const READ = 5000;

/** The longest captions of a run, by their letters: among them is the one that takes the most lines. */
/** The caption of every step of a run, in order: `captions(events)[k]` is what step k + 1 says. */
export function captions(events: readonly TraceEvent[]): string[] {
  const before = emptyState();
  const after = emptyState();
  return events.map((event) => {
    apply(after, event);
    const text = describe(event, before, after);
    apply(before, event);
    return text;
  });
}

export function longestCaptions(events: readonly TraceEvent[], count = 12): string[] {
  const before = emptyState();
  const after = emptyState();
  const found = new Set<string>();
  let least = 0;
  for (const event of events.slice(0, READ)) {
    apply(after, event);
    const text = describe(event, before, after);
    apply(before, event);
    if (found.size === count && text.length <= least) continue;
    found.add(text);
    const kept = [...found].sort((a, b) => b.length - a.length).slice(0, count);
    found.clear();
    for (const caption of kept) found.add(caption);
    least = kept[kept.length - 1].length;
  }
  return [...found];
}
