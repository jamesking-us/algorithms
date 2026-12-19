// Constrained decoding: before every choice, a state machine for the wanted format masks the tokens that would
// break it, so the output always parses.
import type { GraphSpec, GridSpec, TracedGraph, TracedGrid, TracedStack, Tracer } from '#algoviz';

const END = '<end>'; // the token that stops decoding

/** Does the token belong to the kind an arrow asks for? A kind is "string", "number" or one exact token. */
function fits(kind: string, token: string): boolean {
  if (kind === 'string') {
    return token[0] === '"';
  }
  if (kind === 'number') {
    return token[0] === '-' || ('0' <= token[0] && token[0] <= '9');
  }
  return token === kind;
}

/** A finite automaton for one output format. Each arrow accepts one kind of token; state 0 is the start. */
class Machine {
  graph: TracedGraph;
  accept: number;
  arrows: [number, string][][]; // (target, kind) by state

  constructor(graph: TracedGraph, kinds: string[], accept: number) {
    this.graph = graph;
    this.accept = accept;
    this.arrows = Array.from({ length: graph.size() }, () => []);
    const edges = graph.edges();
    for (let e = 0; e < edges.length; e++) {
      const { u, v } = edges[e];
      this.arrows[u].push([v, kinds[e]]);
      graph.labelEdge(u, v, kinds[e]);
    }
  }

  /** The state reached by reading `token` in `state`, or -1 if no arrow accepts it. */
  step(state: number, token: string): number {
    for (const [target, kind] of this.arrows[state]) {
      if (fits(kind, token)) {
        return target;
      }
    }
    return -1;
  }
}

/** The allowed token with the highest score in this step's row; the earliest of several equal. -1 if none. */
function highest(scores: TracedGrid, step: number, allowed: boolean[]): number {
  let best = -1;
  for (let c = 0; c < scores.cols(); c++) {
    if (allowed[c] && (best < 0 || scores.realValue(step, c) > scores.realValue(step, best))) {
      best = c;
    }
  }
  return best;
}

/** Take the top-scoring token at every step, whatever it is, until END or the last step. */
function decodeFreely(scores: TracedGrid, tokens: string[], output: TracedStack<string>): string[] {
  const chosen: string[] = [];
  const everything = new Array<boolean>(tokens.length).fill(true);
  for (let step = 0; step < scores.rows(); step++) {
    const best = highest(scores, step, everything);
    scores.mark(step, best, 'pivot');
    output.push(tokens[best]);
    if (tokens[best] === END) {
      break;
    }
    chosen.push(tokens[best]);
  }
  return chosen;
}

/** Run the machine over finished text: it parses if every token has an arrow and the walk ends in the accepting state. */
function parses(machine: Machine, text: string[], t: Tracer): boolean {
  const graph = machine.graph;
  let state = 0;
  for (let i = 0; i < text.length + 1; i++) {
    const token = i < text.length ? text[i] : END;
    const target = machine.step(state, token);
    if (target < 0) {
      graph.markNode(state, 'rejected');
      if (i < text.length) {
        t.note(`Token ${i + 1} is ${token}, which no arrow out of state ${graph.label(state)} accepts: the text does not parse`);
      } else {
        t.note(`The text stops in state ${graph.label(state)}, before the format is complete: it does not parse`);
      }
      return false;
    }
    graph.markNode(state, 'visited');
    state = target;
  }
  if (state !== machine.accept) {
    graph.markNode(state, 'rejected');
    t.note(`The text stops in state ${graph.label(state)}, before the format is complete: it does not parse`);
    return false;
  }
  graph.markNode(state, 'done');
  return true;
}

/** At every step mask the tokens the machine has no arrow for, then take the top-scoring token that is left.
 *
 * Returns the text, or null if the steps ran out before the accepting state was reached. */
function decodeConstrained(
  scores: TracedGrid,
  tokens: string[],
  machine: Machine,
  output: TracedStack<string>,
  t: Tracer,
): string[] | null {
  const graph = machine.graph;
  const chosen: string[] = [];
  let state = 0;
  graph.markNode(state, 'active');
  for (let step = 0; step < scores.rows(); step++) {
    const allowed = tokens.map((token) => machine.step(state, token) >= 0);
    for (let c = 0; c < tokens.length; c++) {
      if (!allowed[c]) {
        scores.mark(step, c, 'rejected');
      }
    }
    const best = highest(scores, step, allowed);
    if (best < 0) {
      t.note(`No token in the vocabulary fits state ${graph.label(state)}: decoding is stuck`);
      return null;
    }
    scores.mark(step, best, 'path');
    output.push(tokens[best]);
    const target = machine.step(state, tokens[best]);
    graph.markEdge(state, target, 'path');
    if (target !== state) {
      graph.markNode(state, 'visited');
    }
    if (tokens[best] !== END) {
      chosen.push(tokens[best]);
    }
    state = target;
    if (state === machine.accept) {
      graph.markNode(state, 'done');
      return chosen;
    }
    graph.markNode(state, 'active');
  }
  t.note(`The steps ran out in state ${graph.label(state)}: a mask cannot finish a text that is cut short`);
  return null;
}

interface Input {
  scores: GridSpec & { col_labels: string[] };
  machine: GraphSpec;
  kinds: string[];
  accept: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('pivot', 'Unconstrained choice');
  t.legend('rejected', 'Not allowed here');
  t.legend('path', 'Constrained choice');
  t.legend('active', 'Current state');
  t.legend('visited', 'State passed');
  t.legend('done', 'Accepted');
  const scores = t.grid('scores', input.scores);
  const tokens = input.scores.col_labels;
  const machine = new Machine(t.graph('machine', input.machine), input.kinds, input.accept);

  const text = decodeFreely(scores, tokens, t.symbolStack('unconstrained output'));
  if (parses(machine, text, t)) {
    t.note('The unconstrained text ' + text.join('') + ' happens to parse: nothing guaranteed it');
  }

  const masked = decodeConstrained(scores, tokens, machine, t.symbolStack('constrained output'), t);
  if (masked !== null) {
    t.note('The constrained text ' + masked.join('') + ' parses: every token followed an arrow of the machine');
  }
}
