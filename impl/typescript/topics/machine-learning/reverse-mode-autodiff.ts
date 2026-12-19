// Reverse-mode automatic differentiation: one forward pass for the values, one backward pass for every derivative.
//
// An expression is a graph: inputs, and operations whose operands are earlier nodes. The forward pass fills in
// each node's value in order. The backward pass starts with gradient 1 at the output and walks the nodes in
// reverse; each node hands its gradient to its operands, multiplied by the local slope of its own operation.
// A node used twice receives two contributions, and they add.
import { fmath, type GraphSpec, type TracedGraph, type Tracer } from '#algoviz';

/** Each node's operands: the nodes with an edge into it, in input order. */
function operandLists(graph: TracedGraph): number[][] {
  const operands: number[][] = [];
  for (let i = 0; i < graph.size(); i++) {
    operands.push([]);
  }
  for (const { u, v } of graph.edges()) {
    operands[v].push(u);
  }
  return operands;
}

/** The value of one operation. */
function evaluate(op: string, args: number[]): number {
  if (op === 'add') {
    let total = 0.0;
    for (const a of args) {
      total += a;
    }
    return total;
  }
  if (op === 'mul') {
    let product = 1.0;
    for (const a of args) {
      product *= a;
    }
    return product;
  }
  if (op === 'tanh') {
    return fmath.tanh(args[0]);
  }
  return fmath.exp(args[0]);
}

/** How fast one operation's result changes with its k-th operand, the others held still. */
function localSlope(op: string, args: number[], value: number, k: number): number {
  if (op === 'add') {
    return 1.0;
  }
  if (op === 'mul') {
    let product = 1.0; // the product of all the other operands
    for (let j = 0; j < args.length; j++) {
      if (j !== k) {
        product *= args[j];
      }
    }
    return product;
  }
  if (op === 'tanh') {
    return 1.0 - value * value;
  }
  return value; // exp is its own slope
}

/** The node as a formula, such as "q = x + y". */
function describe(graph: TracedGraph, op: string, node: number, operands: number[]): string {
  const names = operands.map((u) => graph.label(u));
  if (op === 'add') {
    return graph.label(node) + ' = ' + names.join(' + ');
  }
  if (op === 'mul') {
    return graph.label(node) + ' = ' + names.join(' * ');
  }
  return graph.label(node) + ' = ' + op + '(' + names[0] + ')';
}

/** Fill in every node's value. The nodes are listed in an order in which operands come first. */
function forward(graph: TracedGraph, ops: string[], operands: number[][], inputs: number[], t: Tracer): number[] {
  const values = new Array<number>(graph.size()).fill(0.0);
  let nextInput = 0;
  for (let node = 0; node < graph.size(); node++) {
    graph.markNode(node, 'active');
    if (ops[node] === 'input') {
      values[node] = inputs[nextInput];
      nextInput += 1;
    } else {
      t.note(describe(graph, ops[node], node, operands[node]));
      for (const u of operands[node]) {
        graph.inspect(u, node);
      }
      values[node] = evaluate(ops[node], operands[node].map((u) => values[u]));
    }
    graph.setValue(node, values[node]);
    graph.markNode(node, 'done');
  }
  return values;
}

/** A number with at most three decimals, written out by hand so every language prints the same text. */
function brief(x: number): string {
  const scaled = Math.trunc((x >= 0.0 ? x : -x) * 1000.0 + 0.5);
  if (scaled === 0) {
    return '0';
  }
  let text = String(Math.floor(scaled / 1000));
  const fraction = scaled % 1000;
  if (fraction > 0) {
    let digits = String(1000 + fraction).slice(1);
    while (digits.endsWith('0')) {
      digits = digits.slice(0, -1);
    }
    text += '.' + digits;
  }
  return x < 0.0 ? '-' + text : text;
}

/** The derivative of the last node with respect to every node, in one sweep from the output back. */
function backward(graph: TracedGraph, ops: string[], operands: number[][], values: number[]): number[] {
  const gradients = new Array<number>(graph.size()).fill(0.0);
  const reached = new Array<boolean>(graph.size()).fill(false);
  const output = graph.size() - 1;
  gradients[output] = 1.0; // the output changes one for one with itself
  reached[output] = true;
  graph.setValue(output, 1.0);
  for (let node = output; node >= 0; node--) {
    // Every node that uses this one has already been handled, so its gradient is complete.
    graph.markNode(node, 'active');
    if (!reached[node]) {
      graph.setValue(node, 0.0); // the output does not depend on this node at all
    }
    const args = operands[node].map((u) => values[u]);
    for (let k = 0; k < operands[node].length; k++) {
      const u = operands[node][k];
      const slope = localSlope(ops[node], args, values[node], k);
      graph.labelEdge(u, node, brief(slope));
      gradients[u] += gradients[node] * slope;
      graph.setValue(u, gradients[u]);
      if (!reached[u]) {
        graph.markNode(u, 'frontier');
        reached[u] = true;
      }
    }
    graph.markNode(node, 'done');
  }
  return gradients;
}

interface Input {
  ops: string[];
  graph: GraphSpec;
  inputs: number[];
}

export function run(input: Input, t: Tracer): void {
  const ops = input.ops;
  t.legend('frontier', 'Gradient still collecting');
  const valueGraph = t.graph('values', input.graph);
  const operands = operandLists(valueGraph);
  const values = forward(valueGraph, ops, operands, input.inputs, t);
  t.set('output', values[valueGraph.size() - 1]);

  t.note("Backward pass: the output's gradient is 1; each node passes its gradient back, times the slope on the edge");
  const gradientGraph = t.graph('gradients', input.graph);
  const gradients = backward(gradientGraph, ops, operands, values);
  const output = gradientGraph.size() - 1;
  for (let node = 0; node < gradientGraph.size(); node++) {
    if (ops[node] === 'input') {
      t.set('d' + gradientGraph.label(output) + '/d' + gradientGraph.label(node), gradients[node]);
    }
  }
}
