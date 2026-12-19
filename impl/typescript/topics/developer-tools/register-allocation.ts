// Register allocation: work out where each temporary of a piece of straight-line code is live, then
// fit the temporaries into k registers twice, by linear scan over live intervals and by colouring the
// interference graph.
import type { GraphSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

const REGISTER_STATES = ['path', 'tree', 'pivot']; // the mark that stands for each register

/** Temporaries start with a small letter. `return` is a keyword, and a name that ends with a
 * bracket, such as `f(`, is a function. */
function isVariable(token: string): boolean {
  return token[0] >= 'a' && token[0] <= 'z' && !token.endsWith('(') && token !== 'return';
}

/** Tokens as source text: spaces between them, except inside the brackets of a call. */
function join(tokens: string[]): string {
  let text = '';
  for (const [k, token] of tokens.entries()) {
    if (k > 0 && !tokens[k - 1].endsWith('(') && token !== ')' && token !== ',') {
      text += ' ';
    }
    text += token;
  }
  return text;
}

interface Statement {
  def?: string;
  expr: string[];
}

/** Straight-line code over temporaries, and k registers to keep them in.
 *
 * A statement is {"def": temporary, "expr": tokens} or, for one that assigns nothing, {"expr": tokens}.
 * Every temporary is written before it is read. `register[v]` is the register a temporary ends up
 * in, or -1 if it is spilled to memory. */
class Allocator {
  t: Tracer;
  k: number;
  names: string[] = [];
  target: number[] = []; // the temporary each statement assigns, or -1
  uses: number[][] = []; // the temporaries each statement reads
  lines: number;
  count: number;
  liveOut: number[]; // bit v is set when temporary v is needed after the statement
  start: number[]; // first and last statement that mentions each temporary
  end: number[];
  live: TracedGrid;
  result: TracedGrid;

  constructor(code: Statement[], registers: number, t: Tracer) {
    if (registers < 1 || registers > REGISTER_STATES.length) {
      throw new Error(`the number of registers must be from 1 to ${REGISTER_STATES.length}`);
    }
    this.t = t;
    this.k = registers;
    const labels: string[] = [];
    for (const [number, statement] of code.entries()) {
      const reads: number[] = [];
      for (const token of statement.expr) {
        if (isVariable(token)) {
          if (!this.names.includes(token)) {
            throw new Error(`${token} is read before it is written`);
          }
          if (!reads.includes(this.names.indexOf(token))) {
            reads.push(this.names.indexOf(token));
          }
        }
      }
      this.uses.push(reads);
      const name = statement.def ?? '';
      if (name !== '' && !this.names.includes(name)) {
        this.names.push(name);
      }
      this.target.push(name !== '' ? this.names.indexOf(name) : -1);
      const text = join(statement.expr);
      labels.push(name === '' ? `${number + 1}: ${text}` : `${number + 1}: ${name} = ${text}`);
    }
    this.lines = code.length;
    this.count = this.names.length;
    this.liveOut = new Array<number>(this.lines).fill(0);
    this.start = new Array<number>(this.count).fill(-1);
    this.end = new Array<number>(this.count).fill(-1);
    this.live = t.table('live', labels, this.names);
    this.result = t.table('registers', ['linear scan', 'colouring'], this.names);
  }

  /** Walk the code backwards. A temporary is live after a statement if a later statement reads
   * it before any statement writes it again. */
  liveness(): void {
    let live = 0;
    for (let line = this.lines - 1; line > -1; line--) {
      this.liveOut[line] = live;
      for (let v = 0; v < this.count; v++) {
        if ((live >> v) & 1) {
          this.live.mark(line, v, 'done');
        }
      }
      if (this.target[line] !== -1) {
        live &= ~(1 << this.target[line]);
        this.live.setText(line, this.target[line], 'def');
      }
      for (const v of this.uses[line]) {
        live |= 1 << v;
        this.live.setText(line, v, v === this.target[line] ? 'both' : 'use');
      }
    }
  }

  /** Each temporary's interval: from the first statement that mentions it to the last. Linear
   * scan keeps no more than this, so it cannot see a gap in which the value is not needed.
   * Returns the number of cells that lie in such a gap. */
  intervals(): number {
    for (let line = 0; line < this.lines; line++) {
      for (const v of [...this.uses[line], this.target[line]]) {
        if (v !== -1) {
          if (this.start[v] === -1) {
            this.start[v] = line;
          }
          this.end[v] = line;
        }
      }
    }
    let holes = 0;
    for (let v = 0; v < this.count; v++) {
      for (let line = this.start[v]; line < this.end[v]; line++) {
        if (!((this.liveOut[line] >> v) & 1)) {
          this.live.mark(line, v, 'visited');
          holes += 1;
        }
      }
    }
    return holes;
  }

  /** Write where a temporary lives into the table of results. */
  show(row: number, v: number, register: number): void {
    if (register === -1) {
      this.result.setText(row, v, 'mem');
      this.result.mark(row, v, 'target');
    } else {
      this.result.setText(row, v, `r${register + 1}`);
      this.result.mark(row, v, REGISTER_STATES[register]);
    }
  }

  /** Take the intervals in order of their start. `active` holds the intervals that occupy a
   * register now, in order of their end. An interval that starts when every register is taken
   * forces a spill: of itself or of the active interval that ends last, whichever ends later. */
  linearScan(): number[] {
    const order = [...Array(this.count).keys()].sort((a, b) => this.start[a] - this.start[b] || a - b);
    const register = new Array<number>(this.count).fill(-1);
    const free = new Array<boolean>(this.k).fill(true);
    const active: number[] = [];
    for (const v of order) {
      while (active.length > 0 && this.end[active[0]] <= this.start[v]) {
        free[register[active.shift()!]] = true; // its last use is here or earlier: the register is free
      }
      if (active.length === this.k) {
        const last = active[active.length - 1];
        if (this.end[last] > this.end[v]) {
          this.t.note(`No register is free for ${this.names[v]}: ${this.names[last]} is needed for `
            + `longer, so it is spilled and ${this.names[v]} takes its register`);
          register[v] = register[last];
          register[last] = -1;
          this.show(0, last, -1);
          active.pop();
        } else {
          this.t.note(`No register is free for ${this.names[v]}, and no active interval ends `
            + `later than it does: ${this.names[v]} is spilled`);
        }
      } else {
        register[v] = free.indexOf(true);
      }
      if (register[v] !== -1) {
        free[register[v]] = false;
        let place = 0;
        while (place < active.length && this.end[active[place]] <= this.end[v]) {
          place += 1;
        }
        active.splice(place, 0, v);
      }
      this.show(0, v, register[v]);
      this.t.set('active', active.map((u) => this.names[u]).join(' '));
    }
    this.t.set('active', null);
    return register;
  }

  /** The interference graph: two temporaries are joined when one is assigned while the other is
   * live, so they cannot share a register. */
  interference(): GraphSpec {
    const edges: [number, number][] = [];
    for (let line = 0; line < this.lines; line++) {
      const d = this.target[line];
      for (let v = 0; v < this.count; v++) {
        if (d !== -1 && v !== d && ((this.liveOut[line] >> v) & 1)) {
          const edge: [number, number] = [Math.min(d, v), Math.max(d, v)];
          if (!edges.some((e) => e[0] === edge[0] && e[1] === edge[1])) {
            edges.push(edge);
          }
        }
      }
    }
    return { directed: false, nodes: this.names.map((name) => ({ label: name })), edges };
  }

  /** Simplify: keep removing a temporary with fewer than k neighbours left, since whatever its
   * neighbours get, a register will remain for it. If none is left, remove the one with the most
   * neighbours and hope. Select: put them back in reverse order, each in the lowest register that
   * none of its neighbours has; one that finds none is spilled. */
  colour(graph: TracedGraph): number[] {
    const t = this.t;
    const neighbours: number[][] = this.names.map(() => []);
    for (const { u, v } of graph.edges()) {
      neighbours[u].push(v);
      neighbours[v].push(u);
    }
    const degree = neighbours.map((n) => n.length);
    for (let v = 0; v < this.count; v++) {
      graph.setValue(v, degree[v]);
    }
    const removed = new Array<boolean>(this.count).fill(false);
    const stack = t.stack('stack', 'interference');
    for (let step = 0; step < this.count; step++) {
      let pick = -1;
      for (let v = 0; v < this.count; v++) {
        if (!removed[v] && degree[v] < this.k) {
          pick = v;
          break;
        }
      }
      if (pick === -1) {
        for (let v = 0; v < this.count; v++) {
          if (!removed[v] && (pick === -1 || degree[v] > degree[pick])) {
            pick = v;
          }
        }
        graph.markNode(pick, 'frontier');
        t.note('Every temporary left has as many neighbours as there are registers, or more: '
          + `${this.names[pick]} has the most, so it is removed in the hope that a register is left for it`);
      }
      removed[pick] = true;
      stack.push(pick);
      graph.markNode(pick, 'rejected');
      for (const u of neighbours[pick]) {
        if (!removed[u]) {
          degree[u] -= 1;
          graph.setValue(u, degree[u]);
        }
      }
    }
    const register = new Array<number>(this.count).fill(-1);
    while (!stack.empty()) {
      const v = stack.pop();
      const taken = new Array<boolean>(this.k).fill(false);
      for (const u of graph.neighbors(v)) {
        if (!removed[u] && register[u] !== -1) {
          taken[register[u]] = true;
        }
      }
      removed[v] = false;
      if (taken.includes(false)) {
        register[v] = taken.indexOf(false);
        graph.markNode(v, REGISTER_STATES[register[v]]);
      } else {
        graph.markNode(v, 'target');
        t.note(`No register is left for ${this.names[v]}: its neighbours hold every one, so it is spilled`);
      }
      this.show(1, v, register[v]);
    }
    return register;
  }
}

export function run(input: { registers: number; code: Statement[] }, t: Tracer): void {
  const k = input.registers;
  t.legend('done', 'Live after this line');
  t.legend('visited', 'In the interval, not live');
  t.legend('rejected', 'Removed from the graph');
  t.legend('frontier', 'May have to be spilled');
  t.legend('target', 'Spilled to memory');
  for (let r = 0; r < Math.min(k, REGISTER_STATES.length); r++) {
    t.legend(REGISTER_STATES[r], `In register r${r + 1}`);
  }
  t.set('registers', k);
  const allocator = new Allocator(input.code, k, t);
  allocator.liveness();
  const holes = allocator.intervals();
  if (holes > 0) {
    t.note('Some intervals have gaps in which the value is not needed. Linear scan keeps the register '
      + 'through the gap; the interference graph does not join temporaries across it');
  }
  const scan = allocator.linearScan();
  const graph = t.graph('interference', allocator.interference());
  const coloured = allocator.colour(graph);
  t.set('spilled by linear scan', scan.filter((r) => r === -1).length);
  t.set('spilled by colouring', coloured.filter((r) => r === -1).length);
}
