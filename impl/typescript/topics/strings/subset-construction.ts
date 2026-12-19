// Subset construction: turn an NFA into a DFA whose states are the sets of states the NFA can be in.
import type { GraphSpec, TracedGraph, TracedNode, TracedNodes, Tracer } from '#algoviz';

function setName(states: number[]): string {
  return '{' + states.map((s) => String(s)).join(',') + '}';
}

/** A, B, C, ... for the DFA's states, in the order they are found. */
function stateName(k: number): string {
  return k < 26 ? String.fromCharCode('A'.charCodeAt(0) + k) : `S${k}`;
}

/**
 * The NFA is a graph whose edges carry letters, or nothing (ε). The DFA is built as linked nodes.
 *
 * Every DFA state stands for a set of NFA states, closed under ε-transitions. Its transition
 * on a letter leads to the set the NFA can reach by reading that letter from any of them.
 */
class SubsetConstruction {
  private readonly t: Tracer;
  private readonly start: number;
  private readonly accepting: boolean[];
  private readonly arrows: [number, string][][]; // the arrows out of each state, in input order: (target, letters); no letters means ε
  private readonly alphabet: string[];
  private readonly nfa: TracedGraph;
  private readonly dfa: TracedNodes;
  private readonly sets: number[][] = []; // the NFA states of each DFA state
  private readonly found = new Map<string, number>(); // a set's name to its DFA state
  private readonly states: TracedNode[] = [];
  private readonly loops: string[] = []; // the letters on which each DFA state stays where it is

  constructor(input: Input, t: Tracer) {
    this.t = t;
    const n = input.nodes.length;
    this.start = input.start;
    this.accepting = new Array<boolean>(n).fill(false);
    for (const s of input.accept) {
      this.accepting[s] = true;
    }
    // The arrows out of each state, in input order: (target, letters); no letters means ε.
    this.arrows = Array.from({ length: n }, () => []);
    const loops: string[] = new Array<string>(n).fill('');
    for (const [u, v, letters] of input.edges) {
      this.arrows[u].push([v, letters]);
      if (u === v) {
        loops[u] += letters !== '' ? letters : 'ε';
      }
    }
    const letterSet = new Set<string>();
    for (const [, , letters] of input.edges) {
      for (const letter of letters) {
        letterSet.add(letter);
      }
    }
    this.alphabet = [...letterSet].sort((a, b) => (a < b ? -1 : a > b ? 1 : 0));

    // The drawing cannot show an arrow from a state to itself, so a loop's letters go in the label.
    const nodes: GraphSpec['nodes'] = [];
    for (let s = 0; s < n; s++) {
      const label = String(s) + (loops[s] !== '' ? ' ↺' + loops[s] : '');
      nodes.push({ label, x: input.nodes[s][0], y: input.nodes[s][1] });
    }
    const edges = input.edges.filter(([u, v]) => u !== v).map(([u, v]) => [u, v]);
    this.nfa = t.graph('nfa', { directed: true, nodes, edges });
    for (const [u, v, letters] of input.edges) {
      if (u !== v) {
        this.nfa.labelEdge(u, v, letters !== '' ? [...letters].join(',') : 'ε');
      }
    }
    for (let s = 0; s < n; s++) {
      if (this.accepting[s]) {
        this.nfa.markNode(s, 'target');
      }
    }

    this.dfa = t.nodes('dfa', 'tree');
  }

  /** How an NFA state is drawn when it is not in play: accepting states stay marked. */
  private rest(s: number): string {
    return this.accepting[s] ? 'target' : 'idle';
  }

  /** The NFA states one arrow labelled `letter` away from any of `states`. */
  private move(states: number[], letter: string): number[] {
    const reached: number[] = [];
    for (const s of states) {
      for (const [v, letters] of this.arrows[s]) {
        if (letters.includes(letter)) {
          this.nfa.inspect(s, v);
          if (!reached.includes(v)) {
            reached.push(v);
            this.nfa.markNode(v, 'frontier');
          }
        }
      }
    }
    return reached;
  }

  /** `states` and every NFA state reachable from them along ε-arrows alone, in increasing order. */
  private closure(states: number[]): number[] {
    const inside: boolean[] = new Array<boolean>(this.arrows.length).fill(false);
    for (const s of states) {
      inside[s] = true;
    }
    const stack = [...states];
    while (stack.length > 0) {
      const s = stack.pop()!;
      for (const [v, letters] of this.arrows[s]) {
        if (letters === '') {
          this.nfa.inspect(s, v);
          if (!inside[v]) {
            inside[v] = true;
            this.nfa.markNode(v, 'frontier');
            stack.push(v);
          }
        }
      }
    }
    const result: number[] = [];
    for (let s = 0; s < inside.length; s++) {
      if (inside[s]) {
        result.push(s);
      }
    }
    return result;
  }

  /** The DFA state for a set of NFA states, made if the set has not been seen before. */
  private stateFor(states: number[]): number {
    const name = setName(states);
    const known = this.found.get(name);
    if (known !== undefined) {
      return known;
    }
    const k = this.sets.length;
    this.sets.push(states);
    this.found.set(name, k);
    this.states.push(this.dfa.create(k, stateName(k)));
    this.loops.push('');
    this.t.set(stateName(k), name);
    this.states[k].mark('frontier');
    return k;
  }

  build(): void {
    this.nfa.markNode(this.start, 'frontier');
    this.stateFor(this.closure([this.start]));
    for (const s of this.sets[0]) {
      this.nfa.markNode(s, this.rest(s));
    }
    let k = 0;
    while (k < this.sets.length) { // the states not yet processed are those from k on, in the order found
      const current = this.sets[k];
      this.states[k].mark('active');
      for (const s of current) {
        this.nfa.markNode(s, 'active');
      }
      for (const letter of this.alphabet) {
        this.t.set('letter', letter);
        const reached = this.closure(this.move(current, letter));
        if (reached.length > 0) { // no arrow at all is left out, rather than leading to an empty set
          const target = this.stateFor(reached);
          if (target === k) {
            this.loops[k] += letter;
            this.states[k].note('↺' + this.loops[k]);
          } else {
            this.states[k].setChild(letter, this.states[target]);
          }
        }
        for (const s of reached) {
          this.nfa.markNode(s, current.includes(s) ? 'active' : this.rest(s));
        }
      }
      for (const s of current) {
        this.nfa.markNode(s, this.rest(s));
      }
      this.states[k].mark('done');
      k += 1;
    }
    this.t.set('letter', null);
    for (let k = 0; k < this.sets.length; k++) {
      if (this.sets[k].some((s) => this.accepting[s])) {
        this.states[k].mark('target');
      }
    }
  }
}

interface Input {
  nodes: [number, number][];
  edges: [number, number, string][];
  start: number;
  accept: number[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('target', 'Accepting');
  t.legend('done', 'Processed');
  new SubsetConstruction(input, t).build();
}
