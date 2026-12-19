// Regular expressions by Thompson's construction: compile the expression to an NFA, then follow every path at once.
import type { GraphSpec, TracedGraph, TracedText, Tracer } from '#algoviz';

/** A node of the expression's syntax tree. */
class Tree {
  readonly kind: string; // "char", "cat", "alt", "star", "plus" or "opt"
  readonly at: number; // where its character or operator stands in the expression; -1 for "cat"
  readonly left: Tree | null;
  readonly right: Tree | null;
  state = -1; // the state made for it; "cat" makes none
  // The room its states take in the drawing: columns, and half rows.
  readonly width: number;
  readonly height: number;

  constructor(kind: string, at: number, left: Tree | null = null, right: Tree | null = null) {
    this.kind = kind;
    this.at = at;
    this.left = left;
    this.right = right;
    if (kind === 'char') {
      this.width = 1;
      this.height = 2;
    } else if (kind === 'cat') { // side by side
      this.width = left!.width + right!.width;
      this.height = Math.max(left!.height, right!.height);
    } else if (kind === 'alt') { // the split state, then one side above the other
      this.width = 1 + Math.max(left!.width, right!.width);
      this.height = left!.height + right!.height;
    } else { // a repetition: the split state under the body
      this.width = left!.width;
      this.height = left!.height + 2;
    }
  }
}

/**
 * Reads an expression made of characters, `|`, `*`, `+`, `?` and parentheses.
 *
 * alternation = sequence { "|" sequence };  sequence = repeat { repeat };
 * repeat = atom { "*" | "+" | "?" };  atom = character | "(" alternation ")".
 * The expression is taken to be well formed.
 */
class Parser {
  private readonly source: string;
  private pos = 0;

  constructor(source: string) {
    this.source = source;
  }

  peek(): string {
    return this.pos < this.source.length ? this.source[this.pos] : '';
  }

  alternation(): Tree {
    let tree = this.sequence();
    while (this.peek() === '|') {
      const at = this.pos;
      this.pos += 1;
      const right = this.sequence();
      tree = new Tree('alt', at, tree, right);
    }
    return tree;
  }

  sequence(): Tree {
    let tree = this.repeat();
    while (!['', '|', ')'].includes(this.peek())) {
      const right = this.repeat();
      tree = new Tree('cat', -1, tree, right);
    }
    return tree;
  }

  repeat(): Tree {
    let tree = this.atom();
    while (['*', '+', '?'].includes(this.peek())) {
      const kind = this.peek() === '*' ? 'star' : this.peek() === '+' ? 'plus' : 'opt';
      tree = new Tree(kind, this.pos, tree);
      this.pos += 1;
    }
    return tree;
  }

  atom(): Tree {
    if (this.peek() === '(') {
      this.pos += 1;
      const tree = this.alternation();
      this.pos += 1; // the closing parenthesis
      return tree;
    }
    const tree = new Tree('char', this.pos);
    this.pos += 1;
    return tree;
  }
}

/** A piece of the machine under construction: where it starts, and its arrows that lead nowhere yet. */
class Fragment {
  readonly start: number;
  readonly exits: [number, number][]; // (state, 0) is the state's arrow `out`; (state, 1) is `out1`

  constructor(start: number, exits: [number, number][]) {
    this.start = start;
    this.exits = exits;
  }
}

/**
 * The machine. States are numbered from 0 in the order they are made.
 *
 * A character state reads its character and moves on along `out`. A split state reads
 * nothing and moves on along both `out` and `out1`. The accepting state has no arrow.
 */
class Nfa {
  private readonly regex: TracedText;
  private readonly label: string[] = []; // what a state shows: its character, its operator, or "ok"
  private readonly reads: string[] = []; // the character a state reads, or "" if it reads nothing
  private readonly out: number[] = [];
  private readonly out1: number[] = [];
  private readonly column: number[] = []; // where the state is drawn
  private readonly row: number[] = [];
  private readonly accept: number;
  private readonly start: number;
  private readonly graph: TracedGraph;
  private readonly seen: number[];

  constructor(regex: TracedText, t: Tracer) {
    this.regex = regex;
    const source = regex.toString();

    const tree = new Parser(source).alternation();
    const whole = this.build(tree, source);
    this.accept = this.addState('ok', '', -1);
    this.patch(whole.exits, this.accept);
    this.start = whole.start;

    this.place(tree, 0, 0);
    this.column[this.accept] = tree.width;
    this.row[this.accept] = Math.floor(tree.height / 2);
    this.graph = t.graph('nfa', this.drawing(tree.width, tree.height));
    t.note('A letter state reads its letter and moves on; an operator state moves on without reading');
    this.seen = new Array<number>(this.label.length).fill(-1); // the last step at which each state was reached
  }

  private addState(label: string, reads: string, at: number): number {
    this.label.push(label);
    this.reads.push(reads);
    this.out.push(-1);
    this.out1.push(-1);
    this.column.push(0);
    this.row.push(0);
    if (at >= 0) {
      this.regex.mark(at, 'done');
    }
    return this.label.length - 1;
  }

  /** Point every loose arrow at the target. */
  private patch(exits: [number, number][], target: number): void {
    for (const [state, which] of exits) {
      if (which === 0) {
        this.out[state] = target;
      } else {
        this.out1[state] = target;
      }
    }
  }

  /** Thompson's construction: one case for each kind of node, working upwards from the characters. */
  private build(tree: Tree, source: string): Fragment {
    if (tree.kind === 'char') {
      const state = this.addState(source[tree.at], source[tree.at], tree.at);
      tree.state = state;
      return new Fragment(state, [[state, 0]]);
    }
    const left = this.build(tree.left!, source);
    if (tree.kind === 'cat') { // left, then right
      const right = this.build(tree.right!, source);
      this.patch(left.exits, right.start);
      return new Fragment(left.start, right.exits);
    }
    if (tree.kind === 'alt') { // a split state chooses left or right
      const right = this.build(tree.right!, source);
      const state = this.addState('|', '', tree.at);
      tree.state = state;
      this.out[state] = left.start;
      this.out1[state] = right.start;
      return new Fragment(state, [...left.exits, ...right.exits]);
    }
    // The three repetitions: a split state either enters the body or leaves.
    const state = this.addState(source[tree.at], '', tree.at);
    tree.state = state;
    this.out[state] = left.start;
    if (tree.kind === 'opt') { // the body once, or not at all
      return new Fragment(state, [...left.exits, [state, 1]]);
    }
    this.patch(left.exits, state); // after the body, back to the choice
    if (tree.kind === 'star') { // the choice comes first: the body may be skipped
      return new Fragment(state, [[state, 1]]);
    }
    return new Fragment(left.start, [[state, 1]]); // plus: the body comes first
  }

  /**
   * Lay the states out left to right in the order the text meets them, in a box whose corner is given.
   *
   * The two sides of an alternation go above one another, and the split state of a
   * repetition goes under the body it repeats.
   */
  private place(tree: Tree, column: number, row: number): void {
    if (tree.kind === 'char') {
      this.column[tree.state] = column;
      this.row[tree.state] = row + 1;
    } else if (tree.kind === 'cat') {
      const left = tree.left!;
      const right = tree.right!;
      this.place(left, column, row + Math.floor((tree.height - left.height) / 2));
      this.place(right, column + left.width, row + Math.floor((tree.height - right.height) / 2));
    } else if (tree.kind === 'alt') {
      this.column[tree.state] = column;
      this.row[tree.state] = row + Math.floor(tree.height / 2);
      this.place(tree.left!, column + 1, row);
      this.place(tree.right!, column + 1, row + tree.left!.height);
    } else {
      this.place(tree.left!, column, row);
      const under = tree.kind === 'plus' ? column + tree.width - 1 : column;
      this.column[tree.state] = under;
      this.row[tree.state] = row + tree.left!.height + 1;
    }
  }

  /** The machine in the standard graph shape. A node's label is what the state reads, or its operator. */
  private drawing(columns: number, rows: number): GraphSpec {
    const nodes: GraphSpec['nodes'] = [];
    const edges: number[][] = [];
    for (let s = 0; s < this.label.length; s++) {
      const x = 0.04 + 0.92 * this.column[s] / columns;
      const y = 0.5 + 0.4 * (2 * this.row[s] - rows) / Math.max(1, rows - 2);
      nodes.push({ label: this.label[s], x, y });
      if (this.out[s] >= 0) {
        edges.push([s, this.out[s]]);
      }
      if (this.out1[s] >= 0) {
        edges.push([s, this.out1[s]]);
      }
    }
    return { directed: true, nodes, edges };
  }

  /** Add a state to the set being gathered. A split state is passed through at once, along both arrows. */
  private reach(state: number, step: number, reached: number[]): void {
    if (this.seen[state] === step) {
      return;
    }
    this.seen[state] = step;
    if (this.out1[state] >= 0) { // only split states have a second arrow
      this.graph.inspect(state, this.out[state]);
      this.reach(this.out[state], step, reached);
      this.graph.inspect(state, this.out1[state]);
      this.reach(this.out1[state], step, reached);
      return;
    }
    reached.push(state);
    this.graph.markNode(state, 'frontier');
  }

  /** Does the expression match the whole text? Keeps the set of states the machine could be in. */
  matches(text: TracedText, t: Tracer): boolean {
    let current: number[] = [];
    this.reach(this.start, 0, current);
    for (const state of current) {
      this.graph.markNode(state, 'active');
    }
    t.set('active', current.length);
    for (let i = 0; i < text.size(); i++) {
      text.pointer('i', i);
      const letter = text.get(i);
      const reached: number[] = [];
      for (const state of current) {
        if (this.reads[state] === letter) {
          this.graph.inspect(state, this.out[state]);
          this.reach(this.out[state], i + 1, reached);
        }
      }
      for (const state of current) {
        if (this.seen[state] !== i + 1) {
          this.graph.markNode(state, 'idle');
        }
      }
      for (const state of reached) {
        this.graph.markNode(state, 'active');
      }
      current = reached;
      t.set('active', current.length);
      if (current.length === 0) {
        t.note('No state is left: no text that begins like this can match');
        return false;
      }
    }
    if (current.includes(this.accept)) {
      this.graph.markNode(this.accept, 'done');
      t.note('The text has been read and ok is among the states: it matches');
      return true;
    }
    t.note('The text has been read and ok is not among the states: no match');
    return false;
  }
}

interface Input {
  regex: string;
  text: string;
}

export function run(input: Input, t: Tracer): void {
  const regex = t.text('regex', input.regex);
  const text = t.text('text', input.text);
  text.align(regex, 0); // one picture: the text under the expression
  const nfa = new Nfa(regex, t);
  nfa.matches(text, t);
}
