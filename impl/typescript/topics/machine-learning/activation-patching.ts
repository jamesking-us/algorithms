// Activation patching: find which parts of a network carry a behaviour by transplanting activations between two runs.
//
// The network is run on a clean input and on a corrupted input that changes its answer. Then, for one
// component at a time, the corrupted run is repeated with that component's activation overwritten by its
// value from the clean run. How far the output moves back towards the clean output is that component's
// share of the behaviour, on this pair of inputs. The network is small and fixed: its weights are the input.
import type { GraphSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

/** A feed-forward network given as a graph: an edge u -> v with weight w feeds w times u's activation into v.
 *
 * Nodes are listed so that every edge runs forward. A node with no incoming edge is an input. Every other
 * node adds up what its edges bring and applies ReLU, except the last node, the output, which only adds. */
class Network {
  readonly size: number;
  readonly incoming: [number, number][][] = [];
  readonly inputs: number[] = [];
  readonly output: number;

  constructor(graph: TracedGraph) {
    this.size = graph.size();
    for (let v = 0; v < this.size; v++) {
      this.incoming.push([]);
    }
    for (const { u, v, weight } of graph.edges()) {
      this.incoming[v].push([u, weight]);
    }
    for (let v = 0; v < this.size; v++) {
      if (this.incoming[v].length === 0) {
        this.inputs.push(v);
      }
    }
    this.output = this.size - 1;
  }

  /** The units that can be patched: everything between the inputs and the output. */
  components(): number[] {
    const result: number[] = [];
    for (let v = 0; v < this.size; v++) {
      if (this.incoming[v].length > 0 && v !== this.output) {
        result.push(v);
      }
    }
    return result;
  }

  /** Every node's activation for the given input values. A patched node takes the given value instead. */
  run(values: number[], patch: Map<number, number>): number[] {
    const activation = new Array<number>(this.size).fill(0.0);
    for (let k = 0; k < this.inputs.length; k++) {
      activation[this.inputs[k]] = values[k];
    }
    for (let v = 0; v < this.size; v++) {
      const patched = patch.get(v);
      if (patched !== undefined) {
        activation[v] = patched;
      } else if (this.incoming[v].length > 0) {
        let total = 0.0;
        for (const [u, weight] of this.incoming[v]) {
          total += weight * activation[u];
        }
        activation[v] = v === this.output || total > 0.0 ? total : 0.0;
      }
    }
    return activation;
  }
}

/** Show a run node by node: each node's incoming edges light up, then its activation appears. */
function showForward(network: Network, graph: TracedGraph, shown: (number | null)[], activation: number[]): void {
  for (let v = 0; v < network.size; v++) {
    for (const [u] of network.incoming[v]) {
      graph.inspect(u, v);
    }
    graph.setValue(v, activation[v]);
    shown[v] = activation[v];
  }
}

/** Put a run's activations beside the nodes, touching only those that differ from what is on screen. */
function display(graph: TracedGraph, shown: (number | null)[], activation: number[]): void {
  for (let v = 0; v < activation.length; v++) {
    if (shown[v] === null || shown[v] !== activation[v]) {
      graph.setValue(v, activation[v]);
      shown[v] = activation[v];
    }
  }
}

/** A share as a whole percentage, rounded half away from zero. */
function percent(share: number): number {
  const scaled = share * 100.0;
  return scaled >= 0.0 ? Math.trunc(scaled + 0.5) : -Math.trunc(-scaled + 0.5);
}

/** Re-run the corrupted input with these units held at their clean values; record the share restored. */
function patchAndMeasure(
  network: Network,
  graph: TracedGraph,
  table: TracedGrid,
  row: number,
  units: number[],
  clean: number[],
  corrupted: number[],
  corruptedInput: number[],
  shown: (number | null)[],
): number {
  const patch = new Map<number, number>();
  for (const v of units) {
    graph.markNode(v, 'pivot');
    patch.set(v, clean[v]);
  }
  const patched = network.run(corruptedInput, patch);
  display(graph, shown, patched);
  const out = network.output;
  table.setReal(row, 2, patched[out]);
  const restored = percent((patched[out] - corrupted[out]) / (clean[out] - corrupted[out]));
  table.set(row, 3, restored);
  for (const v of units) {
    graph.markNode(v, 'idle');
  }
  display(graph, shown, corrupted);
  return restored;
}

interface Input {
  network: GraphSpec;
  together: number[][];
  clean: number[];
  corrupted: number[];
}

export function run(input: Input, t: Tracer): void {
  const graph = t.graph('network', input.network);
  const network = new Network(graph);
  t.legend('pivot', 'Patched');
  const components = network.components();
  const groups = input.together;
  const rows = components.map((v) => graph.label(v));
  for (const group of groups) {
    rows.push(group.map((v) => graph.label(v)).join('+'));
  }
  const table = t.table('patching', rows, ['clean', 'corrupted', 'output', 'restored %']);
  const shown = new Array<number | null>(network.size).fill(null);
  const out = network.output;

  const clean = network.run(input.clean, new Map());
  showForward(network, graph, shown, clean);
  for (let k = 0; k < components.length; k++) {
    table.setReal(k, 0, clean[components[k]]);
  }
  t.set('clean output', clean[out]);

  t.note('The corrupted input: only the activations that change are rewritten');
  const corrupted = network.run(input.corrupted, new Map());
  display(graph, shown, corrupted);
  for (let k = 0; k < components.length; k++) {
    table.setReal(k, 1, corrupted[components[k]]);
  }
  t.set('corrupted output', corrupted[out]);
  if (clean[out] === corrupted[out]) {
    t.note('Both inputs give the same output: there is no difference for a patch to restore');
    return;
  }

  const single: number[] = [];
  for (let k = 0; k < components.length; k++) {
    single.push(patchAndMeasure(network, graph, table, k, [components[k]], clean, corrupted, input.corrupted, shown));
  }
  let best = 0;
  for (let k = 0; k < components.length; k++) {
    if (single[k] > single[best]) {
      best = k;
    }
  }
  if (components.length > 0) {
    t.note(`Patching ${rows[best]} alone restores ${single[best]}% of the clean output`);
  }
  for (let k = 0; k < groups.length; k++) {
    const row = components.length + k;
    const together = patchAndMeasure(network, graph, table, row, groups[k], clean, corrupted, input.corrupted, shown);
    let apart = 0;
    for (const v of groups[k]) {
      apart += single[components.indexOf(v)];
    }
    t.note(`Patched together, ${rows[row]} restore ${together}%; their single patches add up to ${apart}%`);
  }
}
