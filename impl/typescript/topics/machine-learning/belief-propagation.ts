// Belief propagation (sum-product): find the marginal probability of every variable of a graphical model
// by passing messages along its edges. A message from i to j says, for each value of j, how well that value
// fits everything on i's side of the edge. On a tree two sweeps give the exact marginals; on a graph with a
// loop the same updates are simply repeated, and the answer is an approximation.
import type { TracedGraph, Tracer } from '#algoviz';

type Pair = number[]; // a number for the value 0 and a number for the value 1

/** An edge of the input: its two ends and its table of weights. */
type EdgeSpec = [number, number, number[][]];

function normalised(weights: Pair): Pair {
  const total = weights[0] + weights[1];
  return [weights[0] / total, weights[1] / total];
}

/** A probability as text with two decimals, the same in every language. */
function twoPlaces(p: number): string {
  const hundredths = Math.trunc(p * 100.0 + 0.5);
  return `${Math.floor(hundredths / 100)}.${Math.floor(hundredths / 10) % 10}${hundredths % 10}`;
}

/** A probability rounded to three decimals, for showing. */
function threePlaces(p: number): number {
  return Math.trunc(p * 1000.0 + 0.5) / 1000.0;
}

/** A probability as text with three decimals and no leading zero, short enough for a table cell. */
function cellText(p: number): string {
  const thousandths = Math.trunc(p * 1000.0 + 0.5);
  if (thousandths >= 1000) {
    return '1';
  }
  return `.${Math.floor(thousandths / 100)}${Math.floor(thousandths / 10) % 10}${thousandths % 10}`;
}

/** Binary variables, each with its own evidence (a weight for 0 and for 1), and a table on every
 * edge giving a weight to each pair of values of its two ends. The probability of a full assignment
 * is proportional to the product of all those weights. */
class Model {
  readonly evidence: Pair[];
  readonly ends: [number, number][];
  readonly table: number[][][]; // table[e][value of first end][value of second end]
  readonly graph: TracedGraph;
  readonly count: number;
  readonly source: number[] = [];
  readonly target: number[] = [];
  message: Pair[];
  readonly incoming: number[][] = []; // the messages that arrive at each variable

  constructor(evidence: Pair[], edges: EdgeSpec[], graph: TracedGraph) {
    this.evidence = evidence;
    this.ends = edges.map((edge): [number, number] => [edge[0], edge[1]]);
    this.table = edges.map((edge) => edge[2]);
    this.graph = graph;
    this.count = evidence.length;
    // Each edge carries two messages. Message 2e goes from its first end to its second, 2e + 1 back.
    for (const [u, v] of this.ends) {
      this.source.push(u, v);
      this.target.push(v, u);
    }
    this.message = this.source.map(() => [0.5, 0.5]);
    for (let i = 0; i < evidence.length; i++) {
      this.incoming.push([]);
    }
    for (let m = 0; m < this.source.length; m++) {
      this.incoming[this.target[m]].push(m);
    }
  }

  /** The edge's weight for the sender of message m having one value and the receiver another. */
  compatibility(m: number, fromValue: number, toValue: number): number {
    const table = this.table[Math.floor(m / 2)];
    return m % 2 === 0 ? table[fromValue][toValue] : table[toValue][fromValue];
  }

  /** Message m worked out from the messages given. For each value of the receiver: sum, over
   * the sender's values, of the sender's evidence, times the edge's weight, times every message
   * the sender has received except the one from the receiver. */
  computed(m: number, messages: Pair[]): Pair {
    const i = this.source[m];
    const result = [0.0, 0.0];
    for (let toValue = 0; toValue < 2; toValue++) {
      for (let fromValue = 0; fromValue < 2; fromValue++) {
        let product = this.evidence[i][fromValue] * this.compatibility(m, fromValue, toValue);
        for (const other of this.incoming[i]) {
          if (other !== (m ^ 1)) { // m ^ 1 is the message coming back along the same edge
            product *= messages[other][fromValue];
          }
        }
        result[toValue] += product;
      }
    }
    return normalised(result);
  }

  /** A variable's marginal as the messages have it: its evidence times every incoming message. */
  belief(i: number): Pair {
    const weights = [this.evidence[i][0], this.evidence[i][1]];
    for (const m of this.incoming[i]) {
      weights[0] *= this.message[m][0];
      weights[1] *= this.message[m][1];
    }
    return normalised(weights);
  }

  /** Compute one message from the current ones and show it on its edge. */
  send(m: number): void {
    this.message[m] = this.computed(m, this.message);
    this.graph.labelEdge(this.source[m], this.target[m], twoPlaces(this.message[m][1]));
  }

  showBeliefs(): void {
    for (let i = 0; i < this.count; i++) {
      this.graph.setValue(i, threePlaces(this.belief(i)[1]));
    }
  }

  /** Whether the graph is connected and has no loop: one edge fewer than it has variables. */
  isTree(): boolean {
    if (this.ends.length !== this.count - 1) {
      return false;
    }
    const reached = new Array<boolean>(this.count).fill(false);
    reached[0] = true;
    const stack = [0];
    while (stack.length > 0) {
      const i = stack.pop()!;
      for (const m of this.incoming[i]) {
        if (!reached[this.source[m]]) {
          reached[this.source[m]] = true;
          stack.push(this.source[m]);
        }
      }
    }
    return reached.every((r) => r);
  }

  /** The first sweep: every variable below i sends towards i, then i sends towards the root.
   * `towards` is the message i sends upwards, or -1 at the root. */
  collect(i: number, towards: number): void {
    for (const m of this.incoming[i]) {
      if (towards === -1 || m !== (towards ^ 1)) { // not the message from above
        this.collect(this.source[m], m);
      }
    }
    if (towards !== -1) {
      this.send(towards);
      this.graph.markEdge(this.source[towards], this.target[towards], 'path');
    }
  }

  /** The second sweep: i sends to every variable below it, and they pass it on downwards.
   * `towards` is the message i sent upwards in the first sweep, or -1 at the root. */
  distribute(i: number, towards: number): void {
    for (const m of this.incoming[i]) {
      if (towards === -1 || m !== (towards ^ 1)) {
        const down = m ^ 1; // the answer to the message that came up this edge
        this.send(down);
        this.graph.markEdge(i, this.target[down], 'path');
        this.distribute(this.target[down], m);
      }
    }
  }

  /** The true probability that each variable is 1, by adding up all 2^n assignments. */
  exact(): number[] {
    let total = 0.0;
    const ones = new Array<number>(this.count).fill(0.0);
    for (let assignment = 0; assignment < 1 << this.count; assignment++) {
      let weight = 1.0;
      for (let i = 0; i < this.count; i++) {
        weight *= this.evidence[i][(assignment >> i) & 1];
      }
      for (const [e, [u, v]] of this.ends.entries()) {
        weight *= this.table[e][(assignment >> u) & 1][(assignment >> v) & 1];
      }
      total += weight;
      for (let i = 0; i < this.count; i++) {
        if (((assignment >> i) & 1) === 1) {
          ones[i] += weight;
        }
      }
    }
    return ones.map((weight) => weight / total);
  }
}

/** Repeat the message update on every edge, all messages at once from the round before, until
 * no message moves by more than `tolerance`. Returns the rounds run, or -1 if it never settled. */
function loopy(model: Model, maxRounds: number, tolerance: number, watch: number, truth: number, t: Tracer): number {
  const chart = t.plot('belief', ['loopy belief', 'exact'], 'round', `P(${model.graph.label(watch)} = 1)`);
  chart.add('loopy belief', 0, model.belief(watch)[1]);
  chart.add('exact', 0, truth);
  for (let roundNumber = 1; roundNumber <= maxRounds; roundNumber++) {
    t.set('round', roundNumber);
    const fresh = model.message.map((_, m) => model.computed(m, model.message));
    let change = 0.0;
    for (let m = 0; m < fresh.length; m++) {
      let moved = fresh[m][1] - model.message[m][1];
      if (moved < 0.0) {
        moved = -moved;
      }
      if (moved > change) {
        change = moved;
      }
      const text = twoPlaces(fresh[m][1]);
      if (roundNumber === 1 || text !== twoPlaces(model.message[m][1])) {
        model.graph.labelEdge(model.source[m], model.target[m], text);
      }
    }
    model.message = fresh;
    model.showBeliefs();
    chart.add('loopy belief', roundNumber, model.belief(watch)[1]);
    chart.add('exact', roundNumber, truth);
    if (change < tolerance) {
      return roundNumber;
    }
  }
  return -1;
}

interface Input {
  variables: { label: string; x: number; y: number }[];
  evidence: Pair[];
  edges: EdgeSpec[];
  max_rounds: number;
  tolerance: number;
  watch: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('path', 'Message sent');
  t.legend('done', 'Agrees with the exact answer');
  t.legend('target', 'Differs from the exact answer');
  const names = input.variables.map((variable) => variable.label);
  const arcs: number[][] = [];
  for (const edge of input.edges) {
    arcs.push([edge[0], edge[1]]);
    arcs.push([edge[1], edge[0]]);
  }
  const graph = t.graph('model', { directed: true, nodes: input.variables, edges: arcs });
  const model = new Model(input.evidence, input.edges, graph);
  const table = t.table('marginals', names, ['evidence', 'belief', 'exact']);
  for (let i = 0; i < model.count; i++) {
    table.setText(i, 0, cellText(normalised(model.evidence[i])[1]));
  }
  const truth = model.exact();
  let summary: string;
  if (model.isTree()) {
    t.note(`The graph is a tree. First sweep: every variable sends towards ${names[0]}, leaves first`);
    model.collect(0, -1);
    t.note(`Second sweep: ${names[0]} sends back out, and each variable passes it on`);
    model.distribute(0, -1);
    model.showBeliefs();
    summary = 'Two sweeps, one message each way on every edge';
  } else {
    t.note(
      'The graph has a loop, so no order of sending finishes the job. Every edge starts with ' +
        '0.50 each way and all messages are updated together, round after round',
    );
    const rounds = loopy(model, input.max_rounds, input.tolerance, input.watch, truth[input.watch], t);
    summary =
      rounds !== -1
        ? `The messages settled after ${rounds} rounds`
        : `The messages were still moving after ${input.max_rounds} rounds`;
  }
  let worst = 0.0;
  for (let i = 0; i < model.count; i++) {
    const belief = model.belief(i)[1];
    table.setText(i, 1, cellText(belief));
    table.setText(i, 2, cellText(truth[i]));
    const gap = belief > truth[i] ? belief - truth[i] : truth[i] - belief;
    table.mark(i, 1, gap < 0.0005 ? 'done' : 'target');
    if (gap > worst) {
      worst = gap;
    }
  }
  if (worst < 0.0005) {
    t.note(`${summary}. Every belief equals the marginal found by adding up all ${1 << model.count} assignments`);
  } else if (worst < 0.01) {
    t.note(
      `${summary}. Every belief is within 0.01 of the marginal found by adding up all ` +
        `${1 << model.count} assignments: close, but not exact`,
    );
  } else {
    t.note(
      `${summary}. The beliefs are off by up to ${twoPlaces(worst)} from the marginals found by ` +
        `adding up all ${1 << model.count} assignments`,
    );
  }
}
