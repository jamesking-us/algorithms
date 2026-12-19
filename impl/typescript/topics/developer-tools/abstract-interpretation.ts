// Abstract interpretation with intervals: run a program on ranges of values instead of values, joining
// ranges where paths meet and widening at loop headers so that the run ends, then narrow once, and use
// the ranges to prove that an array index stays in bounds.
import type { GraphSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

const INF = 1_000_000_000; // a bound this large stands for infinity

/** A bound as text. */
function bound(value: number): string {
  if (value >= INF) {
    return '∞';
  }
  if (value <= -INF) {
    return '-∞';
  }
  return String(value);
}

function interval(lo: number, hi: number): string {
  return `[${bound(lo)}, ${bound(hi)}]`;
}

function clamp(value: number): number {
  return Math.max(-INF, Math.min(INF, value));
}

/** The smallest state that covers both. A state holds lo and hi for each variable in turn. */
function join(a: number[], b: number[]): number[] {
  const out: number[] = [];
  for (let k = 0; k < a.length; k += 2) {
    out.push(Math.min(a[k], b[k]));
    out.push(Math.max(a[k + 1], b[k + 1]));
  }
  return out;
}

/** A bound that has moved since last time is not followed step by step: it jumps to infinity. */
function widen(old: number[], next: number[]): number[] {
  const out: number[] = [];
  for (let k = 0; k < old.length; k += 2) {
    out.push(next[k] >= old[k] ? old[k] : -INF);
    out.push(next[k + 1] <= old[k + 1] ? old[k + 1] : INF);
  }
  return out;
}

/** Take back what widening gave away: an infinite bound is replaced by the recomputed one. */
function narrow(old: number[], next: number[]): number[] {
  const out: number[] = [];
  for (let k = 0; k < old.length; k += 2) {
    out.push(old[k] === -INF ? next[k] : old[k]);
    out.push(old[k + 1] === INF ? next[k + 1] : old[k + 1]);
  }
  return out;
}

function sameState(a: number[], b: number[] | null): boolean {
  return b !== null && a.length === b.length && a.every((x, i) => x === b[i]);
}

interface Statement {
  def?: string;
  expr?: string[];
  index?: string;
}

type Guard = (string | number)[];

interface Input {
  cfg: GraphSpec;
  guards: Guard[];
  blocks: Statement[][];
  length: number;
  widening: boolean;
  max_visits: number;
}

/** A control-flow graph whose block 0 is the entry, the statements of each block and a guard on
 * each edge.
 *
 * A statement is {"def": variable, "expr": tokens}, where the tokens are one operand or
 * `operand + operand` or `operand - operand`, or {"index": variable} for an access a[variable] to
 * an array of `length` elements. A guard is [variable, comparison, constant] or [] for an edge that
 * is always taken. `into[b]` is the state on entry to block b, or null while no path is known to
 * reach it. */
class IntervalAnalysis {
  graph: TracedGraph;
  t: Tracer;
  n: number;
  blocks: Statement[][];
  guards: Guard[];
  length: number;
  widening: boolean;
  maxVisits: number;
  edges: [number, number][];
  variables: string[] = [];
  widenAt: boolean[]; // the blocks an edge leads back to: every loop passes through one
  entryRow: number[] = [];
  table: TracedGrid;
  shown: (number | null)[][];
  into: (number[] | null)[];
  visits = 0;

  constructor(graph: TracedGraph, input: Input, t: Tracer) {
    this.graph = graph;
    this.t = t;
    this.n = graph.size();
    this.blocks = input.blocks;
    this.guards = input.guards;
    this.length = input.length;
    this.widening = input.widening;
    this.maxVisits = input.max_visits;
    this.edges = graph.edges().map(({ u, v }) => [u, v]);
    for (const block of this.blocks) {
      for (const statement of block) {
        const name = statement.def !== undefined ? statement.def : statement.index!;
        const tokens = statement.expr ?? [];
        for (const token of [name, ...tokens.filter((tk) => tk[0] >= 'a' && tk[0] <= 'z')]) {
          if (!this.variables.includes(token)) {
            this.variables.push(token);
          }
        }
      }
    }
    for (const guard of this.guards) {
      if (guard.length > 0 && !this.variables.includes(guard[0] as string)) {
        this.variables.push(guard[0] as string);
      }
    }
    this.widenAt = new Array<boolean>(this.n).fill(false);
    for (let k = 0; k < this.edges.length; k++) {
      const [u, v] = this.edges[k];
      if (u >= v) {
        this.widenAt[v] = true;
      }
      if (this.guards[k].length > 0) {
        graph.labelEdge(u, v, `${this.guards[k][0]} ${this.guards[k][1]} ${this.guards[k][2]}`);
      }
    }
    const labels: string[] = [];
    for (let b = 0; b < this.n; b++) {
      this.entryRow.push(labels.length);
      labels.push(`${graph.label(b)} entry`);
      for (const statement of this.blocks[b]) {
        if (statement.def !== undefined) {
          labels.push(`${statement.def} = ${statement.expr!.join(' ')}`);
        } else {
          labels.push(`a[${statement.index!}] = 0`);
        }
      }
    }
    const columns: string[] = [];
    for (const name of this.variables) {
      columns.push(`${name} min`);
      columns.push(`${name} max`);
    }
    this.table = t.table('ranges', labels, columns);
    this.shown = labels.map(() => new Array<number | null>(columns.length).fill(null));
    this.into = new Array<number[] | null>(this.n).fill(null);
  }

  /** Write the range of variable v into a row of the table, if it is not there already. */
  show(row: number, v: number, state: number[]): void {
    for (const c of [2 * v, 2 * v + 1]) {
      if (this.shown[row][c] !== state[c]) {
        this.shown[row][c] = state[c];
        if (-INF < state[c] && state[c] < INF) {
          this.table.set(row, c, state[c]);
        } else {
          this.table.setText(row, c, bound(state[c]));
        }
      }
    }
  }

  showEntry(b: number): void {
    for (let v = 0; v < this.variables.length; v++) {
      this.show(this.entryRow[b], v, this.into[b]!);
    }
  }

  /** The range of a variable, or the single value of a constant. */
  operand(token: string, state: number[]): [number, number] {
    if (this.variables.includes(token)) {
      const v = this.variables.indexOf(token);
      return [state[2 * v], state[2 * v + 1]];
    }
    return [Number(token), Number(token)];
  }

  /** The range of `operand`, `operand + operand` or `operand - operand`. */
  evaluate(tokens: string[], state: number[]): [number, number] {
    let [lo, hi] = this.operand(tokens[0], state);
    if (tokens.length === 1) {
      return [lo, hi];
    }
    let [otherLo, otherHi] = this.operand(tokens[2], state);
    if (tokens[1] === '-') {
      [otherLo, otherHi] = [-otherHi, -otherLo];
    } else if (tokens[1] !== '+') {
      throw new Error(`unknown operator ${tokens[1]}`);
    }
    lo = lo === -INF || otherLo === -INF ? -INF : clamp(lo + otherLo);
    hi = hi === INF || otherHi === INF ? INF : clamp(hi + otherHi);
    return [lo, hi];
  }

  /** The state at the end of block b, given the state at its start. */
  transfer(b: number, start: number[], visible: boolean): number[] {
    const state = [...start];
    for (let k = 0; k < this.blocks[b].length; k++) {
      const statement = this.blocks[b][k];
      let v: number;
      if (statement.def !== undefined) {
        v = this.variables.indexOf(statement.def);
        [state[2 * v], state[2 * v + 1]] = this.evaluate(statement.expr!, state);
      } else {
        v = this.variables.indexOf(statement.index!);
      }
      if (visible) {
        this.show(this.entryRow[b] + 1 + k, v, state);
      }
    }
    return state;
  }

  /** The part of a state in which a guard holds, or null if it holds nowhere in it. */
  refine(state: number[], guard: Guard): number[] | null {
    if (guard.length === 0) {
      return state;
    }
    const v = this.variables.indexOf(guard[0] as string);
    let lo = state[2 * v];
    let hi = state[2 * v + 1];
    const limit = guard[2] as number;
    if (guard[1] === '<') {
      hi = Math.min(hi, limit - 1);
    } else if (guard[1] === '<=') {
      hi = Math.min(hi, limit);
    } else if (guard[1] === '>') {
      lo = Math.max(lo, limit + 1);
    } else if (guard[1] === '>=') {
      lo = Math.max(lo, limit);
    } else {
      throw new Error(`unknown comparison ${guard[1]}`);
    }
    if (lo > hi) {
      return null;
    }
    const out = [...state];
    out[2 * v] = lo;
    out[2 * v + 1] = hi;
    return out;
  }

  /** Push states along the edges until none changes. Returns false if that took more than
   * `max_visits` block visits, in which case the states are not yet safe to use. */
  analyse(): boolean {
    const graph = this.graph;
    const t = this.t;
    const top: number[] = []; // nothing is known about any variable on entry
    for (let v = 0; v < this.variables.length; v++) {
      top.push(-INF, INF);
    }
    this.into[0] = top;
    this.showEntry(0);
    const worklist = t.queue('worklist', 'cfg');
    const queued = new Array<boolean>(this.n).fill(false);
    worklist.push(0);
    queued[0] = true;
    while (!worklist.empty()) {
      if (this.visits === this.maxVisits) {
        return false;
      }
      const b = worklist.pop();
      queued[b] = false;
      this.visits += 1;
      t.set('block visits', this.visits);
      graph.markNode(b, 'active');
      const out = this.transfer(b, this.into[b]!, true);
      for (let k = 0; k < this.edges.length; k++) {
        if (this.edges[k][0] !== b) {
          continue;
        }
        const s = this.edges[k][1];
        const arriving = this.refine(out, this.guards[k]);
        if (arriving === null) {
          continue; // the guard cannot hold: nothing flows along this edge
        }
        const before = this.into[s];
        let merged = before === null ? arriving : join(before, arriving);
        if (this.widening && this.widenAt[s] && before !== null) {
          const widened = widen(before, merged);
          if (!sameState(widened, merged)) {
            t.note(`${this.describe(before, merged)} at the loop header ${graph.label(s)}: `
              + 'widening sends the moving bound to infinity instead of following it');
          }
          merged = widened;
        }
        if (!sameState(merged, before)) {
          this.into[s] = merged;
          this.showEntry(s);
          if (!queued[s]) {
            queued[s] = true;
            worklist.push(s);
          }
        }
      }
      graph.markNode(b, 'visited');
    }
    return true;
  }

  /** The first variable whose range differs between two states, in words. */
  describe(old: number[], next: number[]): string {
    for (let v = 0; v < this.variables.length; v++) {
      if (old[2 * v] !== next[2 * v] || old[2 * v + 1] !== next[2 * v + 1]) {
        return `${this.variables[v]} grew from ${interval(old[2 * v], old[2 * v + 1])} to `
          + `${interval(next[2 * v], next[2 * v + 1])}`;
      }
    }
    return 'nothing changed';
  }

  /** Recompute the entry state of every block once from its predecessors, in block order, and
   * let the result replace infinite bounds. Returns how many blocks improved. */
  narrowingPass(): number {
    let improved = 0;
    for (let b = 1; b < this.n; b++) {
      const current = this.into[b];
      if (current === null) {
        continue;
      }
      let recomputed: number[] | null = null;
      for (let k = 0; k < this.edges.length; k++) {
        const [p, s] = this.edges[k];
        const from = this.into[p];
        if (s === b && from !== null) {
          const arriving = this.refine(this.transfer(p, from, false), this.guards[k]);
          if (arriving !== null) {
            recomputed = recomputed === null ? arriving : join(recomputed, arriving);
          }
        }
      }
      if (recomputed === null) {
        continue;
      }
      const narrowed = narrow(current, recomputed);
      if (!sameState(narrowed, current)) {
        improved += 1;
        this.graph.markNode(b, 'active');
        this.into[b] = narrowed;
        this.showEntry(b);
        this.graph.markNode(b, 'visited');
      }
    }
    for (let b = 0; b < this.n; b++) {
      const entry = this.into[b];
      if (entry !== null) {
        this.transfer(b, entry, true);
      }
    }
    return improved;
  }

  /** Decide every array access: "safe" if the whole range of the index is inside the array,
   * "alarm" if some of it is outside, "unreached" if no path gets to the access. */
  check(): string[] {
    const verdicts: string[] = [];
    for (let b = 0; b < this.n; b++) {
      const entry = this.into[b];
      const state = entry === null ? null : [...entry];
      for (let k = 0; k < this.blocks[b].length; k++) {
        const statement = this.blocks[b][k];
        const row = this.entryRow[b] + 1 + k;
        if (state === null) {
          if (statement.index !== undefined) {
            verdicts.push('unreached');
          }
          continue;
        }
        if (statement.def !== undefined) {
          const v = this.variables.indexOf(statement.def);
          [state[2 * v], state[2 * v + 1]] = this.evaluate(statement.expr!, state);
          continue;
        }
        const index = statement.index!;
        const v = this.variables.indexOf(index);
        const safe = state[2 * v] >= 0 && state[2 * v + 1] <= this.length - 1;
        verdicts.push(safe ? 'safe' : 'alarm');
        this.table.mark(row, 2 * v, safe ? 'done' : 'target');
        this.table.mark(row, 2 * v + 1, safe ? 'done' : 'target');
        if (!safe) {
          this.t.note(`a[${index}] in ${this.graph.label(b)}: ${index} may be `
            + `anywhere in ${interval(state[2 * v], state[2 * v + 1])}, and the array has `
            + `elements 0 to ${this.length - 1}`);
        }
      }
    }
    return verdicts;
  }
}

function countOf(verdicts: string[], verdict: string): number {
  return verdicts.filter((v) => v === verdict).length;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Index proved in bounds');
  t.legend('target', 'Index may be out of bounds');
  t.set('array length', input.length);
  const graph = t.graph('cfg', input.cfg);
  const analysis = new IntervalAnalysis(graph, input, t);
  if (!analysis.analyse()) {
    t.note(`Gave up after ${analysis.visits} block visits with the ranges still growing: nothing is proved. `
      + 'Without widening the analysis needs as many rounds as the loop itself');
    return;
  }
  if (!analysis.widening) {
    const verdicts = analysis.check();
    t.note(`The ranges stopped changing after ${analysis.visits} block visits, with no widening and so `
      + `nothing to narrow. Accesses proved in bounds: ${countOf(verdicts, 'safe')} of ${verdicts.length}`);
    return;
  }
  const first = analysis.check();
  if (first.includes('alarm')) {
    t.note('Widening may have thrown away more than it had to: one narrowing pass, then the check again');
  } else {
    t.note('Every access is proved already. One narrowing pass tightens the infinite bounds all the same');
  }
  analysis.narrowingPass();
  const verdicts = analysis.check();
  t.note(`After ${analysis.visits} block visits and one narrowing pass: ${countOf(verdicts, 'safe')} of `
    + `${verdicts.length} accesses proved in bounds, ${countOf(verdicts, 'alarm')} reported`);
}
