// SSA construction: find which block dominates which, place a phi function wherever two definitions of
// a variable can meet, and rename so that every name is assigned exactly once.
import type { GraphSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

/** Variables start with a small letter. `if` and `return` are keywords, and a name that ends with
 * a bracket, such as `f(`, is a function. */
function isVariable(token: string): boolean {
  return token[0] >= 'a' && token[0] <= 'z' && !token.endsWith('(') && token !== 'if' && token !== 'return';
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

function popcount(x: number): number {
  let count = 0;
  while (x !== 0) {
    count += x & 1;
    x >>>= 1;
  }
  return count;
}

/** A phi function at the top of a block: one argument for each predecessor of the block. */
class Phi {
  variable: number;
  target = '';
  arguments: string[];
  row = -1; // its row in the table of code

  constructor(variable: number, args: number) {
    this.variable = variable;
    this.arguments = new Array<string>(args).fill('');
  }
}

interface Statement {
  def?: string;
  expr: string[];
}

/** A control-flow graph whose block 0 is the entry, and the statements of each block.
 *
 * A statement is {"def": variable, "expr": tokens} for an assignment, or {"expr": tokens} for a
 * branch or a return. A set of blocks is one integer with bit b set when block b is in it. */
class SsaBuilder {
  graph: TracedGraph;
  blocks: Statement[][];
  t: Tracer;
  n: number;
  successors: number[][];
  predecessors: number[][];
  variables: string[] = []; // in order of first appearance
  firstRow: number[] = []; // the row of each block's first statement in the table of code
  code: TracedGrid;
  dom: number[];
  idom: number[];
  frontier: number[];
  phis: Phi[][];
  renamed: string[][]; // the statements of each block in SSA form
  counter: number[];
  stack: number[][]; // version 0 is the value a variable has on entry

  constructor(graph: TracedGraph, blocks: Statement[][], t: Tracer) {
    this.graph = graph;
    this.blocks = blocks;
    this.t = t;
    this.n = graph.size();
    this.successors = [];
    this.predecessors = [];
    for (let b = 0; b < this.n; b++) {
      this.successors.push([]);
      this.predecessors.push([]);
    }
    for (const { u, v } of graph.edges()) {
      this.successors[u].push(v);
      this.predecessors[v].push(u);
    }
    if (this.predecessors[0].length > 0) {
      throw new Error('the entry block must have no predecessor');
    }
    const seen = new Array<boolean>(this.n).fill(false);
    seen[0] = true;
    const stack = [0];
    while (stack.length > 0) {
      const u = stack.pop()!;
      for (const v of this.successors[u]) {
        if (!seen[v]) {
          seen[v] = true;
          stack.push(v);
        }
      }
    }
    if (!seen.every((s) => s)) {
      throw new Error('every block must be reachable from the entry');
    }
    const labels: string[] = [];
    let widest = 1; // the most names one statement reads, or one phi merges
    for (let b = 0; b < this.n; b++) {
      this.firstRow.push(labels.length);
      widest = Math.max(widest, this.predecessors[b].length);
      for (const statement of blocks[b]) {
        const target = statement.def ?? '';
        const tokens = statement.expr;
        const reads = tokens.filter((token) => isVariable(token));
        widest = Math.max(widest, reads.length);
        for (const name of [target, ...reads]) {
          if (name !== '' && !this.variables.includes(name)) {
            this.variables.push(name);
          }
        }
        const text = target === '' ? join(tokens) : `${target} = ${join(tokens)}`;
        labels.push(`${graph.label(b)}: ${text}`);
      }
    }
    this.code = t.table('code', labels, ['defines', ...[...Array(widest).keys()].map((k) => `arg ${k + 1}`)]);
    this.dom = new Array<number>(this.n).fill(0);
    this.idom = new Array<number>(this.n).fill(-1);
    this.frontier = new Array<number>(this.n).fill(0);
    this.phis = this.dom.map(() => []);
    this.renamed = this.dom.map(() => []);
    this.counter = new Array<number>(this.variables.length).fill(0);
    this.stack = this.variables.map(() => [0]);
  }

  /** The labels of a set of blocks. */
  names(blocks: number): string {
    const labels: string[] = [];
    for (let b = 0; b < this.n; b++) {
      if ((blocks >> b) & 1) {
        labels.push(this.graph.label(b));
      }
    }
    return labels.join(' ');
  }

  /** dom[b], the blocks that are on every path from the entry to b. Returns the number of passes.
   *
   * The entry is dominated only by itself. Every other block starts with all blocks and is cut down
   * to itself plus what all its predecessors agree on, until a whole pass changes nothing. */
  dominators(): number {
    const graph = this.graph;
    const t = this.t;
    const everything = (1 << this.n) - 1;
    for (let b = 0; b < this.n; b++) {
      this.dom[b] = b === 0 ? 1 : everything;
      t.set(`dom ${graph.label(b)}`, this.names(this.dom[b]));
    }
    let passes = 0;
    let changed = true;
    while (changed) {
      changed = false;
      passes += 1;
      t.set('pass', passes);
      for (let b = 1; b < this.n; b++) {
        graph.markNode(b, 'active');
        let agreed = everything;
        for (const p of this.predecessors[b]) {
          graph.inspect(p, b);
          agreed &= this.dom[p];
        }
        agreed |= 1 << b;
        if (agreed !== this.dom[b]) {
          this.dom[b] = agreed;
          t.set(`dom ${graph.label(b)}`, this.names(agreed));
          changed = true;
        }
        graph.markNode(b, 'idle');
      }
    }
    t.set('pass', null);
    return passes;
  }

  /** idom[b], the closest block that dominates b and is not b. These links form a tree with the
   * entry at its root.
   *
   * The dominators of a block lie on one chain from the entry, so the closest is the one with the
   * most dominators of its own. */
  immediateDominators(): void {
    for (let b = 1; b < this.n; b++) {
      let best = -1;
      for (let d = 0; d < this.n; d++) {
        if (d !== b && ((this.dom[b] >> d) & 1)) {
          if (best === -1 || popcount(this.dom[d]) > popcount(this.dom[best])) {
            best = d;
          }
        }
      }
      this.idom[b] = best;
    }
    for (let b = 0; b < this.n; b++) {
      this.t.set(`dom ${this.graph.label(b)}`, null);
    }
    for (let b = 1; b < this.n; b++) {
      this.t.set(`idom ${this.graph.label(b)}`, this.graph.label(this.idom[b]));
    }
  }

  /** frontier[b]: the blocks where b's dominance ends. Such a block has a predecessor that b
   * dominates, but b does not strictly dominate the block itself.
   *
   * For each block with several predecessors, climb the idom links from each predecessor and
   * stop at the block's own immediate dominator: every block passed has it in its frontier. */
  frontiers(): void {
    for (let b = 0; b < this.n; b++) {
      if (this.predecessors[b].length < 2) {
        continue;
      }
      for (const p of this.predecessors[b]) {
        this.graph.inspect(p, b);
        let runner = p;
        while (runner !== this.idom[b]) {
          if (!((this.frontier[runner] >> b) & 1)) {
            this.frontier[runner] |= 1 << b;
            this.t.set(`DF ${this.graph.label(runner)}`, this.names(this.frontier[runner]));
          }
          runner = this.idom[runner];
        }
      }
    }
  }

  /** Give a variable a phi at every block in the dominance frontier of a block that assigns it.
   * The phi is itself an assignment, so its block's frontier counts too. Returns the number placed. */
  placePhis(): number {
    const graph = this.graph;
    const t = this.t;
    let placed = 0;
    for (let v = 0; v < this.variables.length; v++) {
      const name = this.variables[v];
      const work: number[] = [];
      for (let b = 0; b < this.n; b++) {
        if (this.blocks[b].some((s) => (s.def ?? '') === name)) {
          work.push(b);
        }
      }
      if (work.length === 0) {
        continue;
      }
      t.set('variable', name);
      const queued = new Array<boolean>(this.n).fill(false);
      for (const b of work) {
        queued[b] = true;
        graph.markNode(b, 'done');
      }
      const hasPhi = new Array<boolean>(this.n).fill(false);
      let found = 0;
      while (work.length > 0) {
        const b = work.shift()!;
        for (let d = 0; d < this.n; d++) {
          if (((this.frontier[b] >> d) & 1) && !hasPhi[d]) {
            hasPhi[d] = true;
            const phi = new Phi(v, this.predecessors[d].length);
            this.phis[d].push(phi);
            found += 1;
            graph.markNode(d, 'target');
            phi.row = this.code.addRow(`${graph.label(d)}: ${name} = phi`);
            this.code.mark(phi.row, 0, 'target');
            t.note(`Phi for ${name} at ${graph.label(d)}: it is in the dominance frontier of `
              + `${graph.label(b)}, which assigns ${name}`);
            if (!queued[d]) {
              queued[d] = true;
              work.push(d);
            }
          }
        }
      }
      if (found === 0) {
        t.note(`No phi for ${name}: the blocks that assign it have empty dominance frontiers`);
      }
      for (let b = 0; b < this.n; b++) {
        if (queued[b]) {
          graph.markNode(b, 'idle');
        }
      }
      placed += found;
    }
    t.set('variable', null);
    return placed;
  }

  /** The name that variable v goes by at this point of the walk. */
  current(v: number): string {
    return `${this.variables[v]}${this.stack[v][this.stack[v].length - 1]}`;
  }

  /** A new name for variable v, which is from now on the current one. */
  fresh(v: number): string {
    this.counter[v] += 1;
    this.stack[v].push(this.counter[v]);
    return this.current(v);
  }

  /** Rename block b, tell the phis of its successors which name arrives from b, rename the blocks
   * b immediately dominates, and then forget the names b introduced. Called on the entry, this
   * walks the whole dominator tree. */
  rename(b: number): void {
    const graph = this.graph;
    graph.markNode(b, 'active');
    const pushed: number[] = [];
    for (const phi of this.phis[b]) {
      phi.target = this.fresh(phi.variable);
      pushed.push(phi.variable);
      this.code.setText(phi.row, 0, phi.target);
    }
    for (let k = 0; k < this.blocks[b].length; k++) {
      const statement = this.blocks[b][k];
      const row = this.firstRow[b] + k;
      const tokens: string[] = [];
      let reads = 0;
      for (let token of statement.expr) {
        if (isVariable(token)) {
          token = this.current(this.variables.indexOf(token));
          reads += 1;
          this.code.setText(row, reads, token);
        }
        tokens.push(token);
      }
      let text = join(tokens);
      if ((statement.def ?? '') !== '') {
        const v = this.variables.indexOf(statement.def!);
        const name = this.fresh(v);
        pushed.push(v);
        this.code.setText(row, 0, name);
        text = `${name} = ${text}`;
      }
      this.renamed[b].push(text);
      this.t.set('in SSA form', text);
    }
    for (const s of this.successors[b]) {
      const position = this.predecessors[s].indexOf(b);
      if (this.phis[s].length > 0) {
        graph.inspect(b, s);
      }
      for (const phi of this.phis[s]) {
        phi.arguments[position] = this.current(phi.variable);
        this.code.setText(phi.row, 1 + position, phi.arguments[position]);
      }
    }
    for (let child = 1; child < this.n; child++) {
      if (this.idom[child] === b) {
        this.rename(child);
      }
    }
    for (const v of [...pushed].reverse()) {
      this.stack[v].pop();
    }
    graph.markNode(b, 'visited');
  }

  /** Run every step. Returns the number of phi functions placed. */
  build(): number {
    this.dominators();
    this.immediateDominators();
    this.frontiers();
    const placed = this.placePhis();
    this.rename(0);
    this.t.set('in SSA form', null);
    return placed;
  }
}

export function run(input: { cfg: GraphSpec; blocks: Statement[][] }, t: Tracer): void {
  t.legend('done', 'Assigns the variable');
  t.legend('target', 'Gets a phi');
  t.legend('visited', 'Renamed');
  t.legend('active', 'Being renamed');
  const graph = t.graph('cfg', input.cfg);
  const builder = new SsaBuilder(graph, input.blocks, t);
  const placed = builder.build();
  if (placed === 0) {
    t.note('No two definitions of a variable ever meet, so no phi was needed: every name is assigned once');
  } else {
    t.note(`${placed} phi function${placed === 1 ? '' : 's'} placed: every name is now assigned exactly once`);
  }
}
