// Message passing in a graph network: every node repeatedly mixes its state with the mean of its neighbours'.
//
// One round is one layer. Each node collects the mean of its neighbours' states (the message), combines it
// with its own state through three weights shared by all nodes, and squashes the result with tanh. After k
// rounds a node's state depends on everything within k hops, and on nothing further away. A readout then
// labels each node by the sign of its state. The weights are given in the input: nothing is trained here.
import { fmath, type GraphSpec, type TracedGraph, type Tracer } from '#algoviz';

interface Weights {
  self: number;
  neighbours: number;
  bias: number;
}

/** The three numbers every node uses: for its own state, for the mean of its neighbours, and a bias. */
class Layer {
  readonly own: number;
  readonly neighbours: number;
  readonly bias: number;

  constructor(weights: Weights) {
    this.own = weights.self;
    this.neighbours = weights.neighbours;
    this.bias = weights.bias;
  }

  update(state: number, message: number): number {
    return fmath.tanh(this.own * state + this.neighbours * message + this.bias);
  }
}

/** Each node's neighbours, in input order, for the rounds that are not shown edge by edge. */
function neighbourLists(graph: TracedGraph): number[][] {
  const lists: number[][] = [];
  for (let i = 0; i < graph.size(); i++) {
    lists.push([]);
  }
  for (const { u, v } of graph.edges()) {
    lists[u].push(v);
    lists[v].push(u);
  }
  return lists;
}

/** One round. Every node reads the states of the round before; none sees a neighbour's new state. */
function messageRound(graph: TracedGraph, adjacent: number[][], layer: Layer, states: number[], detailed: boolean): number[] {
  const fresh: number[] = [];
  for (let v = 0; v < graph.size(); v++) {
    let total = 0.0;
    if (detailed) {
      for (const u of graph.neighbors(v)) {
        total += states[u];
      }
    } else {
      for (const u of adjacent[v]) {
        total += states[u];
      }
    }
    const count = adjacent[v].length;
    const message = count > 0 ? total / count : 0.0;
    fresh.push(layer.update(states[v], message));
  }
  return fresh;
}

/** The class a state stands for: 0 or 1 by its sign, or -1 when it is too close to zero to call. */
function readOut(state: number, margin: number): number {
  if (state > margin) {
    return 0;
  }
  if (state < -margin) {
    return 1;
  }
  return -1;
}

/** Write every node's state beside it and colour the node by what the readout would say now. */
function show(graph: TracedGraph, states: number[], shown: number[], margin: number): void {
  for (let v = 0; v < graph.size(); v++) {
    graph.setValue(v, states[v]);
    const label = readOut(states[v], margin);
    if (label !== shown[v]) {
      graph.markNode(v, label === 0 ? 'done' : label === 1 ? 'target' : 'idle');
      shown[v] = label;
    }
  }
}

/** The smallest and the largest state. */
function spread(states: number[]): [number, number] {
  let low = states[0];
  let high = states[0];
  for (const s of states) {
    low = Math.min(low, s);
    high = Math.max(high, s);
  }
  return [low, high];
}

interface Input {
  graph: GraphSpec;
  weights: Weights;
  margin: number;
  features: number[];
  truth: number[];
  rounds: number;
  detail: number;
}

export function run(input: Input, t: Tracer): void {
  const graph = t.graph('graph', input.graph);
  const layer = new Layer(input.weights);
  const margin = input.margin;
  let states = [...input.features];
  const truth = input.truth;
  const adjacent = neighbourLists(graph);
  t.legend('done', 'Class A');
  t.legend('target', 'Class B');
  const chart = t.plot('states', ['largest', 'smallest'], 'round', 'state');

  const shown = new Array<number>(graph.size()).fill(-1);
  t.set('round', 0);
  show(graph, states, shown, margin);
  let [low, high] = spread(states);
  chart.add('largest', 0, high);
  chart.add('smallest', 0, low);

  const rounds = input.rounds;
  const detail = input.detail;
  for (let r = 1; r <= rounds; r++) {
    t.set('round', r);
    states = messageRound(graph, adjacent, layer, states, r <= detail);
    if (r === detail && rounds > detail) {
      t.note('Later rounds repeat exactly these steps: from here on only the new states are shown');
    }
    show(graph, states, shown, margin);
    [low, high] = spread(states);
    chart.add('largest', r, high);
    chart.add('smallest', r, low);
    t.set('spread', high - low);
  }

  let correct = 0;
  let undecided = 0;
  for (let v = 0; v < graph.size(); v++) {
    const label = readOut(states[v], margin);
    if (label === -1) {
      undecided += 1;
    } else if (label === truth[v]) {
      correct += 1;
    }
  }
  t.set('correct', correct);
  t.set('undecided', undecided);
  const wrong = graph.size() - correct - undecided;
  if (undecided > 0) {
    t.note(`After ${rounds} rounds ${undecided} nodes are still undecided: nothing has reached them, or it has faded`);
  } else if (wrong > 0) {
    t.note(`After ${rounds} rounds the states are nearly equal and ${wrong} nodes carry the other community's label`);
  } else {
    t.note(`After ${rounds} rounds every node carries its own community's label`);
  }
}
