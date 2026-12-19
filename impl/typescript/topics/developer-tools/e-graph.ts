// E-graphs and equality saturation: keep every form of an expression that the rewrite rules can reach
// in one shared structure, instead of committing to one rewrite at a time, and then pick the cheapest.
import type { TracedGrid, Tracer } from '#algoviz';

const UNKNOWN = 1_000_000; // the cost of a class no term has been found for yet

/** An expression or a pattern: an operator with arguments, or a leaf. A leaf whose name starts
 * with `?` is a pattern variable, which matches anything. */
class Term {
  op: string;
  kids: Term[];

  constructor(op: string, kids: Term[]) {
    this.op = op;
    this.kids = kids;
  }
}

/** The term that starts at token `at`, and the index of the token after it. */
function read(tokens: string[], at: number): [Term, number] {
  if (at >= tokens.length || tokens[at] === ')') {
    throw new Error('a term is missing');
  }
  if (tokens[at] !== '(') {
    return [new Term(tokens[at], []), at + 1];
  }
  if (at + 1 >= tokens.length || tokens[at + 1] === '(' || tokens[at + 1] === ')') {
    throw new Error('an operator is missing');
  }
  const term = new Term(tokens[at + 1], []);
  at += 2;
  while (at < tokens.length && tokens[at] !== ')') {
    let kid: Term;
    [kid, at] = read(tokens, at);
    term.kids.push(kid);
  }
  if (at === tokens.length) {
    throw new Error('a closing bracket is missing');
  }
  return [term, at + 1];
}

/** `(* a 2)` is a * 2: an operator and then its arguments, in brackets. A bare word is a leaf. */
function parse(source: string): Term {
  const tokens = source.replaceAll('(', ' ( ').replaceAll(')', ' ) ').split(/\s+/).filter((w) => w !== '');
  const [term, used] = read(tokens, 0);
  if (used !== tokens.length) {
    throw new Error('there is text after the end of the term');
  }
  return term;
}

function show(term: Term): string {
  if (term.kids.length === 0) {
    return term.op;
  }
  const parts = term.kids.map((kid) => (kid.kids.length === 0 ? show(kid) : `(${show(kid)})`));
  return parts.join(` ${term.op} `);
}

function same(a: Term, b: Term): boolean {
  return a.op === b.op && a.kids.length === b.kids.length && a.kids.every((x, i) => same(x, b.kids[i]));
}

class Rule {
  name: string;
  lhs: Term;
  rhs: Term;

  constructor(name: string, lhs: Term, rhs: Term) {
    this.name = name;
    this.lhs = lhs;
    this.rhs = rhs;
  }
}

type Costs = Map<string, number>;

/** What one operator costs; anything the table does not list, such as a leaf, costs 1. */
function costOf(op: string, costs: Costs): number {
  return costs.get(op) ?? 1;
}

function termCost(term: Term, costs: Costs): number {
  let total = costOf(term.op, costs);
  for (const kid of term.kids) {
    total += termCost(kid, costs);
  }
  return total;
}

/** The number of operators and leaves in a term. */
function termSize(term: Term): number {
  let total = 1;
  for (const kid of term.kids) {
    total += termSize(kid);
  }
  return total;
}

// -- rewriting one term at a time ------------------------------------------------------

/** Whether the pattern fits the term, binding the pattern's variables in `bound`. */
function matchTerm(pattern: Term, term: Term, bound: Map<string, Term>): boolean {
  if (pattern.op.startsWith('?')) {
    const already = bound.get(pattern.op);
    if (already !== undefined) {
      return same(already, term);
    }
    bound.set(pattern.op, term);
    return true;
  }
  if (pattern.op !== term.op || pattern.kids.length !== term.kids.length) {
    return false;
  }
  return pattern.kids.every((p, i) => matchTerm(p, term.kids[i], bound));
}

function substitute(pattern: Term, bound: Map<string, Term>): Term {
  if (pattern.op.startsWith('?')) {
    return bound.get(pattern.op)!;
  }
  return new Term(pattern.op, pattern.kids.map((kid) => substitute(kid, bound)));
}

/** Apply the rule at the first place it fits, looking at a term before its arguments. */
function rewriteFirst(term: Term, rule: Rule): Term | null {
  const bound = new Map<string, Term>();
  if (matchTerm(rule.lhs, term, bound)) {
    return substitute(rule.rhs, bound);
  }
  for (let k = 0; k < term.kids.length; k++) {
    const changed = rewriteFirst(term.kids[k], rule);
    if (changed !== null) {
      return new Term(term.op, [...term.kids.slice(0, k), changed, ...term.kids.slice(k + 1)]);
    }
  }
  return null;
}

/** Rewrite destructively: at each step apply the first rule in the list that fits anywhere, and
 * forget the term it replaced. Stops when no rule fits or after `maxSteps` steps. */
function greedy(term: Term, rules: Rule[], maxSteps: number, t: Tracer): Term {
  const strip = t.text('rewriting', show(term).replaceAll(' ', ''));
  for (let step = 1; step < maxSteps + 1; step++) {
    let changed: Term | null = null;
    for (const rule of rules) {
      changed = rewriteFirst(term, rule);
      if (changed !== null) {
        t.set('greedy step', `${step}: ${rule.name}`);
        break;
      }
    }
    if (changed === null) {
      t.note(`No rule fits ${show(term)}: rewriting one step at a time ends here`);
      return term;
    }
    strip.splice(0, strip.size(), show(changed).replaceAll(' ', ''));
    term = changed;
  }
  t.note(`Stopped after ${maxSteps} steps with a rule still fitting`);
  return term;
}

// -- the e-graph -----------------------------------------------------------------------

type Bindings = Map<string, number>;

/** E-nodes grouped into e-classes of equal terms.
 *
 * E-node i has an operator and argument classes. `parent` is a union-find forest over the node
 * numbers: a class is named by the smallest node in it, and `find(i)` gives the class of node i.
 * `memo` maps an operator with its argument classes to the node that already stands for it, so
 * the same term is never stored twice (hash-consing). */
class EGraph {
  t: Tracer;
  costs: Costs;
  maxNodes: number;
  op: string[] = [];
  args: number[][] = [];
  parent: number[] = [];
  alive: boolean[] = []; // false for a node that has become a copy of an earlier one
  shown: number[] = []; // the class each row of the table shows
  memo = new Map<string, number>();
  full = false;
  table: TracedGrid;

  constructor(costs: Costs, maxNodes: number, t: Tracer) {
    this.t = t;
    this.costs = costs;
    this.maxNodes = maxNodes;
    this.table = t.table('e-nodes', [], ['class', 'cost']);
  }

  size(): number {
    return this.op.length;
  }

  find(a: number): number {
    while (this.parent[a] !== a) {
      this.parent[a] = this.parent[this.parent[a]];
      a = this.parent[a];
    }
    return a;
  }

  key(op: string, args: number[]): string {
    return op + '(' + args.map((a) => String(this.find(a))).join(',') + ')';
  }

  /** The class of the term `op(args)`, adding a node for it unless one exists. Returns -1 when
   * the graph is full. */
  add(op: string, args: number[]): number {
    const key = this.key(op, args);
    const known = this.memo.get(key);
    if (known !== undefined) {
      return this.find(known);
    }
    if (this.size() === this.maxNodes) {
      this.full = true;
      return -1;
    }
    const node = this.size();
    this.op.push(op);
    this.args.push(args.map((a) => this.find(a)));
    this.parent.push(node);
    this.alive.push(true);
    this.shown.push(node);
    this.memo.set(key, node);
    const label = args.length === 0 ? op : this.args[node].map((a) => `e${a}`).join(` ${op} `);
    this.table.addRow(`e${node}: ${label}`);
    this.table.set(node, 0, node);
    return node;
  }

  addTerm(term: Term): number {
    return this.add(term.op, term.kids.map((kid) => this.addTerm(kid)));
  }

  /** Declare two classes equal. Returns false if they already were. */
  union(a: number, b: number): boolean {
    a = this.find(a);
    b = this.find(b);
    if (a === b) {
      return false;
    }
    const root = Math.min(a, b);
    const other = Math.max(a, b);
    this.parent[other] = root;
    for (let node = 0; node < this.size(); node++) {
      if (this.shown[node] !== this.find(node)) {
        this.shown[node] = this.find(node);
        this.table.set(node, 0, this.shown[node]);
      }
    }
    return true;
  }

  /** Restore the invariant after unions: two nodes with the same operator and equal argument
   * classes are the same term, so their classes are merged and the later node is retired. */
  rebuild(): void {
    let changed = true;
    while (changed) {
      changed = false;
      const memo = new Map<string, number>();
      for (let node = 0; node < this.size(); node++) {
        if (!this.alive[node]) {
          continue;
        }
        const key = this.key(this.op[node], this.args[node]);
        const first = memo.get(key);
        if (first === undefined) {
          memo.set(key, node);
          continue;
        }
        this.alive[node] = false;
        this.table.mark(node, 0, 'rejected');
        if (this.union(first, node)) {
          changed = true;
        }
      }
      this.memo = memo;
    }
  }

  /** Every way the pattern fits some term of the class, as bindings of its variables to classes. */
  match(pattern: Term, cls: number, bound: Bindings): Bindings[] {
    cls = this.find(cls);
    if (pattern.op.startsWith('?')) {
      const already = bound.get(pattern.op);
      if (already !== undefined) {
        return this.find(already) === cls ? [bound] : [];
      }
      const extended = new Map(bound);
      extended.set(pattern.op, cls);
      return [extended];
    }
    const found: Bindings[] = [];
    for (let node = 0; node < this.size(); node++) {
      if (!this.alive[node] || this.find(node) !== cls) {
        continue;
      }
      if (this.op[node] !== pattern.op || this.args[node].length !== pattern.kids.length) {
        continue;
      }
      let partial = [bound];
      for (let k = 0; k < pattern.kids.length; k++) {
        const extendedAll: Bindings[] = [];
        for (const bindings of partial) {
          extendedAll.push(...this.match(pattern.kids[k], this.args[node][k], bindings));
        }
        partial = extendedAll;
      }
      found.push(...partial);
    }
    return found;
  }

  /** Add the pattern with its variables filled in. Returns its class, or -1 if the graph is full. */
  instantiate(pattern: Term, bound: Bindings): number {
    if (pattern.op.startsWith('?')) {
      return bound.get(pattern.op)!;
    }
    const args: number[] = [];
    for (const kid of pattern.kids) {
      const arg = this.instantiate(kid, bound);
      if (arg === -1) {
        return -1;
      }
      args.push(arg);
    }
    return this.add(pattern.op, args);
  }

  /** Apply every rule everywhere it fits, adding the result beside what it matched instead of
   * in its place, until a round adds nothing. Returns false if a limit stopped it first. */
  saturate(rules: Rule[], ruleTable: TracedGrid, maxIterations: number): boolean {
    const merges = new Array<number>(rules.length).fill(0);
    const shown = new Array<number>(rules.length).fill(-1);
    for (let iteration = 1; iteration < maxIterations + 1; iteration++) {
      this.t.set('iteration', iteration);
      const matches: [number, number, Bindings][] = [];
      for (let r = 0; r < rules.length; r++) {
        let count = 0;
        const size = this.size();
        for (let cls = 0; cls < size; cls++) {
          if (this.find(cls) === cls) {
            for (const bindings of this.match(rules[r].lhs, cls, new Map())) {
              matches.push([r, cls, bindings]);
              count += 1;
            }
          }
        }
        if (count !== shown[r]) {
          shown[r] = count;
          ruleTable.set(r, 0, count);
        }
      }
      const before = this.size();
      let merged = false;
      for (const [r, cls, bindings] of matches) { // all matches were found before anything is changed
        const result = this.instantiate(rules[r].rhs, bindings);
        if (result === -1) {
          break;
        }
        if (this.union(cls, result)) {
          merged = true;
          merges[r] += 1;
          ruleTable.set(r, 1, merges[r]);
        }
      }
      this.rebuild();
      this.t.set('e-nodes', this.size());
      if (this.full) {
        return false;
      }
      if (this.size() === before && !merged) {
        return true;
      }
    }
    return false;
  }

  /** The cheapest term of a class. The cost of a node is its operator's cost plus the cost of
   * the cheapest term of each argument class; repeat until no class gets cheaper. */
  extract(root: number): Term {
    const best = new Array<number>(this.size()).fill(UNKNOWN); // by class: the cost of its cheapest term, and the node at its top
    const choice = new Array<number>(this.size()).fill(-1);
    const nodeCost = new Array<number>(this.size()).fill(UNKNOWN);
    let changed = true;
    while (changed) {
      changed = false;
      for (let node = 0; node < this.size(); node++) {
        if (!this.alive[node]) {
          continue;
        }
        let cost = costOf(this.op[node], this.costs);
        for (const arg of this.args[node]) {
          cost = Math.min(UNKNOWN, cost + best[this.find(arg)]);
        }
        nodeCost[node] = cost;
        const cls = this.find(node);
        if (cost < best[cls]) {
          best[cls] = cost;
          choice[cls] = node;
          changed = true;
        }
      }
    }
    for (let node = 0; node < this.size(); node++) {
      if (this.alive[node] && nodeCost[node] < UNKNOWN) {
        this.table.set(node, 1, nodeCost[node]);
      }
    }
    return this.build(this.find(root), choice);
  }

  build(cls: number, choice: number[]): Term {
    const node = choice[cls];
    this.table.mark(node, 1, 'path');
    return new Term(this.op[node], this.args[node].map((arg) => this.build(this.find(arg), choice)));
  }
}

interface Input {
  expression: string;
  rules: { name: string; lhs: string; rhs: string }[];
  costs: Record<string, number>;
  max_nodes: number;
  max_iterations: number;
  max_greedy_steps: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('rejected', 'Copy of an earlier node');
  t.legend('path', 'In the cheapest term');
  const expression = parse(input.expression);
  const rules = input.rules.map((rule) => new Rule(rule.name, parse(rule.lhs), parse(rule.rhs)));
  const costs: Costs = new Map(Object.entries(input.costs));
  if (termSize(expression) > input.max_nodes) {
    throw new Error('max_nodes is too small to hold the expression');
  }
  const ruleTable = t.table('rules', rules.map((rule) => `${rule.name}: ${show(rule.lhs)} => ${show(rule.rhs)}`),
    ['matches', 'merges']);
  t.set('start cost', termCost(expression, costs));
  const stuck = greedy(expression, rules, input.max_greedy_steps, t);
  t.set('greedy cost', termCost(stuck, costs));

  const graph = new EGraph(costs, input.max_nodes, t);
  const root = graph.addTerm(expression);
  const saturated = graph.saturate(rules, ruleTable, input.max_iterations);
  if (saturated) {
    t.note(`A whole round added nothing: the e-graph is saturated with ${graph.size()} e-nodes, and holds `
      + 'every form the rules can reach');
  } else {
    t.note(`Stopped at the limit with ${graph.size()} e-nodes and rules still adding more: the answer is `
      + 'the best form found so far, not the best there is');
  }
  const best = graph.extract(root);
  t.set('best', show(best));
  t.set('best cost', termCost(best, costs));
}
