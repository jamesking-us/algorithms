// DFA minimisation by Moore's partition refinement: split the states into blocks until no letter can tell two states of a block apart.
import type { GraphSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

/** The letters of each arrow, keyed by "u,v", in input order. */
type Arrows = Map<string, { u: number; v: number; letters: string }>;

function addArrow(arrows: Arrows, u: number, v: number, letters: string): void {
  const key = `${u},${v}`;
  const arrow = arrows.get(key);
  if (arrow === undefined) {
    arrows.set(key, { u, v, letters });
  } else {
    arrow.letters += letters;
  }
}

/**
 * A directed graph in the standard shape. Arrows from a state to itself go in its label instead,
 * since the drawing cannot show them.
 */
function drawing(labels: string[], places: number[][], arrows: Arrows): GraphSpec {
  const nodes: GraphSpec['nodes'] = [];
  for (let s = 0; s < labels.length; s++) {
    const loop = arrows.get(`${s},${s}`)?.letters ?? '';
    const label = labels[s] + (loop !== '' ? ' ↺' + loop : '');
    nodes.push({ label, x: places[s][0], y: places[s][1] });
  }
  const edges: number[][] = [];
  for (const { u, v } of arrows.values()) {
    if (u !== v) {
      edges.push([u, v]);
    }
  }
  return { directed: true, nodes, edges };
}

function labelArrows(graph: TracedGraph, arrows: Arrows): void {
  for (const { u, v, letters } of arrows.values()) {
    if (u !== v) {
      graph.labelEdge(u, v, [...letters].join(','));
    }
  }
}

/** A complete DFA: from every state, one transition on every letter. State 0 is the start. */
class Minimiser {
  private readonly t: Tracer;
  private readonly places: number[][];
  private readonly accepting: boolean[];
  private readonly alphabet: string[];
  private readonly delta: number[][]; // delta[s][c]: where letter c leads from s
  private readonly graph: TracedGraph;
  private readonly table: TracedGrid;
  private reachable: number[] = [];

  constructor(input: Input, t: Tracer) {
    this.t = t;
    this.places = input.nodes;
    const n = this.places.length;
    this.accepting = new Array<boolean>(n).fill(false);
    for (const s of input.accept) {
      this.accepting[s] = true;
    }
    const letterSet = new Set<string>();
    for (const [, , letters] of input.edges) {
      for (const letter of letters) {
        letterSet.add(letter);
      }
    }
    this.alphabet = [...letterSet].sort((a, b) => (a < b ? -1 : a > b ? 1 : 0));
    this.delta = Array.from({ length: n }, () => new Array<number>(this.alphabet.length).fill(0));
    const arrows: Arrows = new Map(); // the letters of each arrow, in input order
    for (const [u, v, letters] of input.edges) {
      addArrow(arrows, u, v, letters);
      for (const letter of letters) {
        this.delta[u][this.alphabet.indexOf(letter)] = v;
      }
    }
    this.graph = t.graph('dfa', drawing(Array.from({ length: n }, (_, s) => String(s)), this.places, arrows));
    labelArrows(this.graph, arrows);
    for (let s = 0; s < n; s++) {
      if (this.accepting[s]) {
        this.graph.markNode(s, 'target');
      }
    }
    this.table = t.table('blocks', Array.from({ length: n }, (_, s) => String(s)), ['block', ...this.alphabet]);
  }

  /** Only states that some input can reach matter: walk the transitions from the start. */
  findReachable(): void {
    const n = this.delta.length;
    const seen: boolean[] = new Array<boolean>(n).fill(false);
    seen[0] = true;
    this.reachable = [0];
    let head = 0;
    while (head < this.reachable.length) {
      const s = this.reachable[head];
      head += 1;
      for (let c = 0; c < this.alphabet.length; c++) {
        const v = this.delta[s][c];
        this.graph.inspect(s, v);
        if (!seen[v]) {
          seen[v] = true;
          this.reachable.push(v);
        }
      }
    }
    this.reachable.sort((a, b) => a - b);
    for (let s = 0; s < n; s++) {
      if (!seen[s]) {
        this.graph.markNode(s, 'rejected');
      }
    }
  }

  /** Moore's algorithm. Returns the number of blocks in the final partition. */
  refine(): number {
    // Round 0: accepting states and the rest. Blocks are numbered in order of their first state.
    let number = new Map<string, number>();
    for (const s of this.reachable) {
      const block = setDefault(number, String(this.accepting[s]));
      this.table.set(s, 0, block);
      this.graph.setValue(s, block);
    }
    let count = number.size;
    this.t.set('blocks', count);
    let rounds = 0;
    while (true) {
      rounds += 1;
      this.t.set('round', rounds);
      // Where does each letter lead, block by block?
      for (const s of this.reachable) {
        for (let c = 0; c < this.alphabet.length; c++) {
          const v = this.delta[s][c];
          this.graph.inspect(s, v);
          const block = this.table.get(v, 0);
          this.table.set(s, 1 + c, block);
        }
      }
      // States stay together only if they agree on their own block and on every letter's.
      number = new Map<string, number>();
      for (const s of this.reachable) {
        const signature: number[] = [];
        for (let col = 0; col < 1 + this.alphabet.length; col++) {
          signature.push(this.table.get(s, col));
        }
        const block = setDefault(number, signature.join(','));
        this.table.set(s, 0, block);
        this.graph.setValue(s, block);
      }
      if (number.size === count) {
        this.t.note(`Round ${rounds} split no block: the ${count} blocks are final`);
        return count;
      }
      this.t.note(`Round ${rounds} split ${count} blocks into ${number.size}`);
      count = number.size;
      this.t.set('blocks', count);
    }
  }

  /** One state per block, placed where its first state is, with the transitions of that state. */
  buildMinimal(count: number): TracedGraph {
    const first: number[] = new Array<number>(count).fill(-1);
    const members: string[] = new Array<string>(count).fill('');
    for (const s of this.reachable) {
      const block = this.table.value(s, 0);
      members[block] += (members[block] !== '' ? ',' : '') + String(s);
      if (first[block] < 0) {
        first[block] = s;
      }
    }
    const arrows: Arrows = new Map();
    for (let block = 0; block < count; block++) {
      for (let c = 0; c < this.alphabet.length; c++) {
        const target = this.table.value(this.delta[first[block]][c], 0);
        addArrow(arrows, block, target, this.alphabet[c]);
      }
    }
    const minimal = this.t.graph('minimal', drawing(members, first.map((s) => this.places[s]), arrows));
    labelArrows(minimal, arrows);
    for (let block = 0; block < count; block++) {
      if (this.accepting[first[block]]) {
        minimal.markNode(block, 'target');
      }
    }
    return minimal;
  }
}

/** Python's dict.setdefault(key, len(dict)): the key's number, given the next one if it is new. */
function setDefault(number: Map<string, number>, key: string): number {
  const known = number.get(key);
  if (known !== undefined) {
    return known;
  }
  number.set(key, number.size);
  return number.size - 1;
}

interface Input {
  nodes: number[][];
  edges: [number, number, string][];
  accept: number[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('target', 'Accepting');
  t.legend('rejected', 'Unreachable');
  const minimiser = new Minimiser(input, t);
  minimiser.findReachable();
  const count = minimiser.refine();
  minimiser.buildMinimal(count);
}
