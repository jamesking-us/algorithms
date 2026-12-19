// Symbolic execution: run a function on unknown inputs, fork at every branch that depends on them,
// carry the condition each path needs, drop paths whose condition nothing satisfies, and solve the
// condition of a path that reaches a failure to get an input that triggers it.
import type { TracedGrid, TracedNode, TracedNodes, TracedStack, Tracer } from '#algoviz';

const NEGATED = new Map<string, string>([['<', '>='], ['>=', '<'], ['>', '<='], ['<=', '>'], ['==', '!='], ['!=', '==']]);

function holds(left: number, comparison: string, right: number): boolean {
  if (comparison === '<') {
    return left < right;
  }
  if (comparison === '<=') {
    return left <= right;
  }
  if (comparison === '>') {
    return left > right;
  }
  if (comparison === '>=') {
    return left >= right;
  }
  if (comparison === '==') {
    return left === right;
  }
  if (comparison === '!=') {
    return left !== right;
  }
  throw new Error(`unknown comparison ${comparison}`);
}

/** One statement of the function, and the row of the table of code it is shown in.
 *
 * `kind` is "def" (target = expr), "if" (condition, then, otherwise), "while" (condition, then) or
 * "fail". An expression is one operand or `operand op operand` with op one of + - *; a condition
 * is `operand comparison operand`. */
class Statement {
  kind: string;
  row: number;
  target = '';
  tokens: string[] = [];
  then: Statement[] = [];
  otherwise: Statement[] = [];

  constructor(kind: string, row: number) {
    this.kind = kind;
    this.row = row;
  }
}

interface Source {
  def?: string;
  expr?: string[];
  if?: string[];
  then?: Source[];
  else?: Source[];
  while?: string[];
  do?: Source[];
}

/** Turn the statements of the input into Statement objects, adding a line of code for each. A
 * line starts with one dot for each block it is nested in. */
function parse(source: Source[], depth: number, labels: string[]): Statement[] {
  const indent = '· '.repeat(depth);
  const out: Statement[] = [];
  for (const item of source) {
    let statement: Statement;
    if (item.def !== undefined) {
      statement = new Statement('def', labels.length);
      statement.target = item.def;
      statement.tokens = item.expr!;
      labels.push(`${indent}${item.def} = ${item.expr!.join(' ')}`);
    } else if (item.if !== undefined) {
      statement = new Statement('if', labels.length);
      statement.tokens = item.if;
      labels.push(`${indent}if ${item.if.join(' ')}:`);
      statement.then = parse(item.then!, depth + 1, labels);
      if (item.else !== undefined && item.else.length > 0) {
        labels.push(`${indent}else:`);
        statement.otherwise = parse(item.else, depth + 1, labels);
      }
    } else if (item.while !== undefined) {
      statement = new Statement('while', labels.length);
      statement.tokens = item.while;
      labels.push(`${indent}while ${item.while.join(' ')}:`);
      statement.then = parse(item.do!, depth + 1, labels);
    } else {
      statement = new Statement('fail', labels.length);
      labels.push(`${indent}fail()`);
    }
    out.push(statement);
  }
  return out;
}

/** `left comparison right`, where each side is a linear expression over the inputs: a coefficient
 * for each input and then a constant. */
class Constraint {
  left: number[];
  comparison: string;
  right: number[];

  constructor(left: number[], comparison: string, right: number[]) {
    this.left = left;
    this.comparison = comparison;
    this.right = right;
  }
}

function sameValue(a: number[], b: number[]): boolean {
  return a.length === b.length && a.every((x, i) => x === b[i]);
}

type Work = [Statement[], number][];

interface Input {
  inputs: string[];
  domain: [number, number];
  unroll: number;
  body: Source[];
}

/** The function, its inputs, and what the exploration has found so far.
 *
 * A symbolic value is a list: the coefficient of each input, then a constant. With inputs x and y,
 * [2, -1, 3] is 2*x - y + 3 and [0, 0, 7] is the number 7. */
class Explorer {
  t: Tracer;
  inputs: string[];
  lo: number;
  hi: number;
  unroll: number;
  body: Statement[];
  code: TracedGrid;
  executed: number[];
  tree: TracedNodes;
  condition: TracedStack<string>;
  constraints: Constraint[] = [];
  names: string[] = []; // the variables assigned so far on this path, and their values
  values: number[][] = [];
  paths = 0;
  solverCalls = 0;
  failures: number[][] = []; // an input for each path that reaches fail()
  outcomes: [string, Constraint[]][] = []; // how each path ended, and its condition

  constructor(input: Input, t: Tracer) {
    this.t = t;
    this.inputs = input.inputs;
    if (!(1 <= this.inputs.length && this.inputs.length <= 2)) {
      throw new Error('one or two inputs');
    }
    [this.lo, this.hi] = input.domain;
    this.unroll = input.unroll;
    const labels = [`f(${this.inputs.join(', ')}):`];
    this.body = parse(input.body, 0, labels);
    this.code = t.table('code', labels, ['runs']);
    this.executed = new Array<number>(labels.length).fill(0);
    this.tree = t.nodes('paths', 'tree');
    this.condition = t.symbolStack('path condition');
  }

  // -- symbolic values -----------------------------------------------------------

  constant(value: number): number[] {
    return [...new Array<number>(this.inputs.length).fill(0), value];
  }

  isConstant(value: number[]): boolean {
    return value.slice(0, -1).every((c) => c === 0);
  }

  operand(token: string): number[] {
    if (this.inputs.includes(token)) {
      const value = this.constant(0);
      value[this.inputs.indexOf(token)] = 1;
      return value;
    }
    if (this.names.includes(token)) {
      return this.values[this.names.indexOf(token)];
    }
    if (token[0] >= 'a' && token[0] <= 'z') {
      throw new Error(`${token} is read before it is written`);
    }
    return this.constant(Number(token));
  }

  /** The symbolic value of `operand` or `operand op operand`. */
  evaluate(tokens: string[]): number[] {
    const left = this.operand(tokens[0]);
    if (tokens.length === 1) {
      return left;
    }
    const right = this.operand(tokens[2]);
    if (tokens[1] === '+') {
      return left.map((a, i) => a + right[i]);
    }
    if (tokens[1] === '-') {
      return left.map((a, i) => a - right[i]);
    }
    if (tokens[1] === '*') {
      if (this.isConstant(left)) {
        return right.map((b) => left[left.length - 1] * b);
      }
      if (this.isConstant(right)) {
        return left.map((a) => a * right[right.length - 1]);
      }
      throw new Error('a product of two unknowns is not linear');
    }
    throw new Error(`unknown operator ${tokens[1]}`);
  }

  /** A linear expression as text, such as `x + 3` or `2*x - y`. */
  text(value: number[]): string {
    let out = '';
    for (let k = 0; k < this.inputs.length; k++) {
      const c = value[k];
      if (c === 0) {
        continue;
      }
      const term = Math.abs(c) === 1 ? this.inputs[k] : `${Math.abs(c)}*${this.inputs[k]}`;
      if (out === '') {
        out = c > 0 ? term : `-${term}`;
      } else {
        out += c > 0 ? ` + ${term}` : ` - ${term}`;
      }
    }
    const c = value[value.length - 1];
    if (out === '') {
      return String(c);
    }
    if (c > 0) {
      out += ` + ${c}`;
    } else if (c < 0) {
      out += ` - ${-c}`;
    }
    return out;
  }

  describe(constraint: Constraint): string {
    return `${this.text(constraint.left)} ${constraint.comparison} ${this.text(constraint.right)}`;
  }

  // -- the solver ----------------------------------------------------------------

  satisfied(constraints: Constraint[], point: number[]): boolean {
    for (const constraint of constraints) {
      let left = constraint.left[constraint.left.length - 1];
      let right = constraint.right[constraint.right.length - 1];
      for (let k = 0; k < point.length; k++) {
        left += constraint.left[k] * point[k];
        right += constraint.right[k] * point[k];
      }
      if (!holds(left, constraint.comparison, right)) {
        return false;
      }
    }
    return true;
  }

  /** Try every combination of input values in the domain, smallest first. Returns the first one
   * that satisfies all the constraints (or null) and, if `countAll`, how many do. */
  solve(constraints: Constraint[], countAll: boolean): [number[] | null, number] {
    this.solverCalls += 1;
    let first: number[] | null = null;
    let count = 0;
    const point = new Array<number>(this.inputs.length).fill(this.lo);
    while (true) {
      if (this.satisfied(constraints, point)) {
        count += 1;
        if (first === null) {
          first = [...point];
        }
        if (!countAll) {
          break;
        }
      }
      let k = point.length - 1;
      while (k >= 0 && point[k] === this.hi) {
        point[k] = this.lo;
        k -= 1;
      }
      if (k < 0) {
        break;
      }
      point[k] += 1;
    }
    return [first, count];
  }

  // -- exploration ---------------------------------------------------------------

  /** A path has ended at this node of the tree. */
  finish(node: TracedNode, outcome: string, state: string): void {
    this.paths += 1;
    this.t.set('paths', this.paths);
    this.outcomes.push([outcome, [...this.constraints]]);
    node.note(outcome);
    node.mark(state);
  }

  /** Add a constraint to the path condition and a child to the tree. If nothing in the domain
   * satisfies the condition any more, the path is dropped and null is returned. */
  branch(node: TracedNode, field: string, label: string, constraint: Constraint): TracedNode | null {
    const child = this.tree.create(0, label);
    node.setChild(field, child);
    this.constraints.push(constraint);
    this.condition.push(this.describe(constraint));
    const [model] = this.solve(this.constraints, false);
    this.t.set('solver calls', this.solverCalls);
    if (model === null) {
      child.note('unsat');
      child.mark('rejected');
      this.leave();
      return null;
    }
    return child;
  }

  /** Back out of the branch taken last. */
  leave(): void {
    this.constraints.pop();
    this.condition.pop();
  }

  /** Run the statements still to do on this path. `work` is a stack of (statements, index of
   * the next one); `unrolled` counts the loop iterations taken so far on this path. */
  explore(work: Work, node: TracedNode, unrolled: number): void {
    while (work.length > 0) {
      const [statements, k] = work[work.length - 1];
      if (k === statements.length) {
        work.pop();
        continue;
      }
      work[work.length - 1] = [statements, k + 1];
      const statement = statements[k];
      this.executed[statement.row] += 1;
      this.code.set(statement.row, 0, this.executed[statement.row]);
      if (statement.kind === 'def') {
        const value = this.evaluate(statement.tokens);
        if (this.names.includes(statement.target)) {
          this.values[this.names.indexOf(statement.target)] = value;
        } else {
          this.names.push(statement.target);
          this.values.push(value);
        }
        this.t.set(statement.target, this.text(value));
        continue;
      }
      if (statement.kind === 'fail') {
        const [found, count] = this.solve(this.constraints, true);
        const model = found!;
        this.t.set('solver calls', this.solverCalls);
        this.failures.push(model);
        this.finish(node, 'BUG', 'target');
        const total = (this.hi - this.lo + 1) ** this.inputs.length;
        const text = model.map((m, i) => `${this.inputs[i]} = ${m}`).join(', ');
        this.t.note(`fail() is reached. Solving the path condition gives ${text}; ${count} of the `
          + `${total} possible inputs take this path`);
        return;
      }
      const left = this.evaluate([statement.tokens[0]]);
      const right = this.evaluate([statement.tokens[2]]);
      const comparison = statement.tokens[1];
      const loop = statement.kind === 'while';
      if (this.isConstant(left) && this.isConstant(right)) {
        // Nothing unknown in the condition: only one way to go, and no fork.
        if (holds(left[left.length - 1], comparison, right[right.length - 1])) {
          if (loop) {
            if (unrolled === this.unroll) {
              this.finish(node, 'cut', 'frontier');
              return;
            }
            unrolled += 1;
            work[work.length - 1] = [statements, k]; // after the body, test the condition again
          }
          work.push([statement.then, 0]);
        } else if (!loop) {
          work.push([statement.otherwise, 0]);
        }
        continue;
      }
      const names = [...this.names];
      const values = [...this.values];
      const below = work.slice(0, -1);
      let source = `${statement.tokens[0]}${comparison}${statement.tokens[2]}`;
      let child = this.branch(node, '0', source, new Constraint(left, comparison, right));
      if (child !== null) {
        if (loop && unrolled === this.unroll) {
          this.finish(child, 'cut', 'frontier');
        } else if (loop) {
          this.explore([...below, [statements, k], [statement.then, 0]], child, unrolled + 1);
        } else {
          this.explore([...below, [statements, k + 1], [statement.then, 0]], child, unrolled);
        }
        this.leave();
      }
      for (let i = 0; i < this.names.length; i++) { // the other branch starts from the values at the fork
        if (i >= names.length) {
          this.t.set(this.names[i], null);
        } else if (!sameValue(this.values[i], values[i])) {
          this.t.set(names[i], this.text(values[i]));
        }
      }
      this.names = names;
      this.values = values;
      const negated = NEGATED.get(comparison)!;
      source = `${statement.tokens[0]}${negated}${statement.tokens[2]}`;
      child = this.branch(node, '1', source, new Constraint(left, negated, right));
      if (child !== null) {
        this.explore([...below, [statements, k + 1], [statement.otherwise, 0]], child, unrolled);
        this.leave();
      }
      return;
    }
    this.finish(node, 'ok', 'done');
  }

  run(): void {
    const root = this.tree.create(0, 'start');
    this.explore([[this.body, 0]], root, 0);
  }
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Ends normally');
  t.legend('target', 'Reaches fail()');
  t.legend('rejected', 'No input takes this path');
  t.legend('frontier', 'Cut off: loop limit reached');
  const explorer = new Explorer(input, t);
  explorer.run();
  const cut = explorer.outcomes.filter(([outcome]) => outcome === 'cut').length;
  let summary = `${explorer.paths} paths explored with ${explorer.solverCalls} solver calls; `
    + `${explorer.failures.length} reach fail()`;
  if (cut > 0) {
    summary += `; ${cut} cut off after ${explorer.unroll} loop iterations, so longer runs were not examined`;
  }
  t.note(summary);
}
