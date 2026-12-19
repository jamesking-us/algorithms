// Taint tracking: mark what untrusted sources return, carry the mark through assignments, joins and
// calls without running the program, and report every path by which it reaches a call that acts. One
// real run of the program then shows which of the reported flows actually happen.
import type { TracedGrid, Tracer } from '#algoviz';

/** A variable (its column in the table), a number, or a piece of text. */
class Operand {
  variable: number; // -1 for a literal
  number: number | null; // null for a variable or for text

  constructor(variable: number, number: number | null) {
    this.variable = variable;
    this.number = number;
  }
}

/** One statement and its row in the table of code.
 *
 * `kind` is "def" (target = operand, or target = operand + operand), "call" (a call, with or
 * without a target) or "if" (`operand comparison operand`, then, otherwise). */
class Statement {
  kind: string;
  row: number;
  target = -1;
  callee = '';
  operands: Operand[] = [];
  comparison = '';
  then: Statement[] = [];
  otherwise: Statement[] = [];

  constructor(kind: string, row: number) {
    this.kind = kind;
    this.row = row;
  }
}

/** A helper function: parameters, body and the variable it returns. */
class Function {
  name: string;
  params: number[] = [];
  locals: number[] = [];
  body: Statement[] = [];
  result = -1;
  headerRow = -1;
  returnRow = -1;

  constructor(name: string) {
    this.name = name;
  }
}

interface Source {
  if?: [string, string, string];
  then?: Source[];
  else?: Source[];
  call?: string;
  args?: string[];
  def?: string;
  expr?: string[];
}

interface FunctionSpec {
  name: string;
  params: string[];
  body: Source[];
  result: string;
}

interface Input {
  sources: string[];
  sanitisers: string[];
  sinks: string[];
  body: Source[];
  functions?: FunctionSpec[];
}

/** A main body and helper functions, turned into statements, lines of code and variables. */
class Program {
  sources: string[];
  sanitisers: string[];
  sinks: string[];
  labels: string[] = []; // the lines of code
  variables: string[] = []; // the columns: every variable of the main body, then of each function
  scope: number[] = []; // which function each variable belongs to, -1 for the main body
  sourceRows: number[] = []; // the lines that call a source; taint label k comes from sourceRows[k]
  functions: Function[];
  body: Statement[];

  constructor(input: Input) {
    this.sources = input.sources;
    this.sanitisers = input.sanitisers;
    this.sinks = input.sinks;
    const specs = input.functions ?? [];
    this.functions = specs.map((f) => new Function(f.name));
    this.body = this.parse(input.body, -1, 0);
    for (const [k, spec] of specs.entries()) {
      const fn = this.functions[k];
      fn.headerRow = this.labels.length;
      this.labels.push(`def ${fn.name}(${spec.params.join(', ')}):`);
      fn.params = spec.params.map((name) => this.variable(name, k));
      fn.body = this.parse(spec.body, k, 1);
      fn.result = this.variable(spec.result, k);
      fn.returnRow = this.labels.length;
      this.labels.push(`  return ${spec.result}`);
      fn.locals = [];
      for (let v = 0; v < this.variables.length; v++) {
        if (this.scope[v] === k) {
          fn.locals.push(v);
        }
      }
    }
    this.labels = this.labels.map((label, row) => `${row + 1}: ${label}`);
  }

  /** The column of a variable, adding one the first time the name is met in its scope. */
  variable(name: string, scope: number): number {
    for (let v = 0; v < this.variables.length; v++) {
      if (this.variables[v] === name && this.scope[v] === scope) {
        return v;
      }
    }
    this.variables.push(name);
    this.scope.push(scope);
    return this.variables.length - 1;
  }

  operand(token: string, scope: number): Operand {
    if (token[0] >= 'a' && token[0] <= 'z') {
      return new Operand(this.variable(token, scope), null);
    }
    if (token[0] === '-' || (token[0] >= '0' && token[0] <= '9')) {
      return new Operand(-1, Number(token));
    }
    return new Operand(-1, null);
  }

  function(name: string): Function | null {
    for (const fn of this.functions) {
      if (fn.name === name) {
        return fn;
      }
    }
    return null;
  }

  parse(source: Source[], scope: number, depth: number): Statement[] {
    const indent = '  '.repeat(depth);
    const out: Statement[] = [];
    for (const item of source) {
      const row = this.labels.length;
      let statement: Statement;
      if (item.if !== undefined) {
        statement = new Statement('if', row);
        const [left, comparison, right] = item.if;
        statement.operands = [this.operand(left, scope), this.operand(right, scope)];
        statement.comparison = comparison;
        this.labels.push(`${indent}if ${left} ${comparison} ${right}:`);
        statement.then = this.parse(item.then!, scope, depth + 1);
        if (item.else !== undefined && item.else.length > 0) {
          this.labels.push(`${indent}else:`);
          statement.otherwise = this.parse(item.else, scope, depth + 1);
        }
      } else if (item.call !== undefined) {
        statement = new Statement('call', row);
        statement.callee = item.call;
        const args = item.args!;
        statement.operands = args.map((token) => this.operand(token, scope));
        let text = `${item.call}(${args.join(', ')})`;
        if (item.def !== undefined) {
          text = `${item.def} = ${text}`;
        }
        if (this.sources.includes(item.call)) {
          this.sourceRows.push(row);
        }
        this.labels.push(indent + text);
        if (item.def !== undefined) {
          statement.target = this.variable(item.def, scope);
        }
      } else {
        statement = new Statement('def', row);
        const tokens = item.expr!;
        statement.operands = [];
        for (let k = 0; k < tokens.length; k += 2) {
          statement.operands.push(this.operand(tokens[k], scope));
        }
        this.labels.push(`${indent}${item.def!} = ${tokens.join(' ')}`);
        statement.target = this.variable(item.def!, scope);
      }
      out.push(statement);
    }
    return out;
  }
}

function hasPair(pairs: [number, number][], a: number, b: number): boolean {
  return pairs.some(([x, y]) => x === a && y === b);
}

/** Follow taint through the program text. Both arms of every `if` are followed, and what
 * either leaves tainted stays tainted after it.
 *
 * `state[v][k]` says how taint label k reached variable v: the number of the last step of its
 * route, or -1 if it has not. A step is a cell of the table, and the step before it. */
class StaticAnalysis {
  program: Program;
  table: TracedGrid;
  flows: TracedGrid;
  t: Tracer;
  count: number;
  stepRow: number[] = [];
  stepColumn: number[] = [];
  stepBefore: number[] = [];
  state: number[][];
  found: [number, number][] = []; // the flows reported: (label, row of the sink)
  calling: string[] = [];

  constructor(program: Program, table: TracedGrid, flows: TracedGrid, t: Tracer) {
    this.program = program;
    this.table = table;
    this.flows = flows;
    this.t = t;
    this.count = program.sourceRows.length;
    this.state = program.variables.map(() => this.clean());
  }

  clean(): number[] {
    return new Array<number>(this.count).fill(-1);
  }

  step(row: number, column: number, before: number): number {
    this.stepRow.push(row);
    this.stepColumn.push(column);
    this.stepBefore.push(before);
    return this.stepRow.length - 1;
  }

  /** Write which sources taint variable v into its cell on a line. */
  show(row: number, v: number): void {
    const numbers: string[] = [];
    for (let k = 0; k < this.count; k++) {
      if (this.state[v][k] !== -1) {
        numbers.push(String(k + 1));
      }
    }
    if (numbers.length > 0) {
      this.table.setText(row, v, 'S' + numbers.join(','));
      this.table.mark(row, v, 'target');
    } else {
      this.table.setText(row, v, 'ok');
      this.table.mark(row, v, 'done');
    }
  }

  /** The target carries every label that some operand carries. */
  assign(row: number, target: number, operands: Operand[]): void {
    const merged = this.clean();
    for (const operand of operands) {
      if (operand.variable !== -1) {
        for (let k = 0; k < this.count; k++) {
          if (merged[k] === -1 && this.state[operand.variable][k] !== -1) {
            merged[k] = this.step(row, target, this.state[operand.variable][k]);
          }
        }
      }
    }
    this.state[target] = merged;
    this.show(row, target);
  }

  /** A sink is called: each label on an argument is a flow from its source to here. */
  report(statement: Statement): void {
    const program = this.program;
    for (const operand of statement.operands) {
      if (operand.variable === -1) {
        continue;
      }
      this.show(statement.row, operand.variable);
      for (let k = 0; k < this.count; k++) {
        let last = this.state[operand.variable][k];
        if (last === -1 || hasPair(this.found, k, statement.row)) {
          continue;
        }
        this.found.push([k, statement.row]);
        const rows: number[] = [];
        while (last !== -1) {
          this.table.mark(this.stepRow[last], this.stepColumn[last], 'path');
          rows.push(this.stepRow[last]);
          last = this.stepBefore[last];
        }
        rows.reverse();
        const route = [...rows, statement.row].map((row) => String(row + 1)).join(' > ');
        const row = this.flows.addRow(`S${k + 1} to ${statement.callee}(): lines ${route}`);
        this.flows.set(row, 0, rows.length);
        this.t.note(`Flow: what the source on line ${program.sourceRows[k] + 1} returned can reach `
          + `${statement.callee}() on line ${statement.row + 1}`);
      }
    }
  }

  call(statement: Statement): void {
    const program = this.program;
    const row = statement.row;
    if (program.sources.includes(statement.callee)) {
      if (statement.target !== -1) {
        const k = program.sourceRows.indexOf(row);
        this.state[statement.target] = this.clean();
        this.state[statement.target][k] = this.step(row, statement.target, -1);
        this.show(row, statement.target);
      }
      return;
    }
    if (program.sinks.includes(statement.callee)) {
      this.report(statement);
    }
    const fn = program.function(statement.callee);
    if (fn !== null) {
      if (this.calling.includes(fn.name)) {
        throw new Error('recursion is not supported');
      }
      this.calling.push(fn.name);
      const arriving: number[][] = [];
      for (const operand of statement.operands) { // read every argument before any parameter is written
        arriving.push(operand.variable === -1 ? this.clean() : this.state[operand.variable]);
      }
      for (const v of fn.locals) {
        this.state[v] = this.clean();
      }
      for (let k = 0; k < fn.params.length; k++) {
        this.state[fn.params[k]] = arriving[k].map(
          (before) => (before === -1 ? -1 : this.step(fn.headerRow, fn.params[k], before)));
        this.show(fn.headerRow, fn.params[k]);
      }
      this.block(fn.body);
      this.show(fn.returnRow, fn.result);
      this.calling.pop();
      if (statement.target !== -1) {
        this.assign(row, statement.target, [new Operand(fn.result, null)]);
      }
      return;
    }
    if (statement.target === -1) {
      return;
    }
    if (program.sanitisers.includes(statement.callee) || program.sinks.includes(statement.callee)) {
      this.state[statement.target] = this.clean(); // whatever went in, the result is clean
      this.show(row, statement.target);
    } else {
      this.assign(row, statement.target, statement.operands); // an unknown function: assume the worst
    }
  }

  block(statements: Statement[]): void {
    for (const statement of statements) {
      if (statement.kind === 'def') {
        this.assign(statement.row, statement.target, statement.operands);
      } else if (statement.kind === 'call') {
        this.call(statement);
      } else {
        const before = this.state.map((labels) => [...labels]);
        this.block(statement.then);
        const afterThen = this.state;
        this.state = before;
        this.block(statement.otherwise);
        for (let v = 0; v < this.state.length; v++) { // tainted after the `if` when tainted at the end of either arm
          for (let k = 0; k < this.count; k++) {
            if (afterThen[v][k] !== -1) {
              this.state[v][k] = afterThen[v][k];
            }
          }
        }
      }
    }
  }
}

/** Execute the program once, with a set of taint labels beside every value.
 *
 * A value is a number, or null for text, whose content is not modelled. */
class Run {
  program: Program;
  table: TracedGrid;
  ran: number; // the column that shows which lines ran
  value: (number | null)[];
  taint: number[]; // bit k is set when label k is on the value
  happened: [number, number][] = []; // (label, row of the sink) for every tainted sink call
  depth = 0;

  constructor(program: Program, table: TracedGrid) {
    this.program = program;
    this.table = table;
    this.ran = program.variables.length;
    this.value = new Array<number | null>(program.variables.length).fill(null);
    this.taint = new Array<number>(program.variables.length).fill(0);
  }

  read(operand: Operand): [number | null, number] {
    if (operand.variable === -1) {
      return [operand.number, 0];
    }
    return [this.value[operand.variable], this.taint[operand.variable]];
  }

  compare(statement: Statement): boolean {
    const [left] = this.read(statement.operands[0]);
    const [right] = this.read(statement.operands[1]);
    if (left === null || right === null) {
      throw new Error('a condition must compare numbers');
    }
    if (statement.comparison === '==') {
      return left === right;
    }
    if (statement.comparison === '!=') {
      return left !== right;
    }
    if (statement.comparison === '<') {
      return left < right;
    }
    if (statement.comparison === '>') {
      return left > right;
    }
    throw new Error(`unknown comparison ${statement.comparison}`);
  }

  block(statements: Statement[]): void {
    const program = this.program;
    for (const statement of statements) {
      this.table.setText(statement.row, this.ran, '✓');
      if (statement.kind === 'if') {
        this.block(this.compare(statement) ? statement.then : statement.otherwise);
        continue;
      }
      let value: number | null = null;
      let taint = 0;
      for (const [k, operand] of statement.operands.entries()) {
        const [number, labels] = this.read(operand);
        taint |= labels;
        if (statement.kind === 'def') { // a sum of numbers is a number; anything else is text
          value = k === 0 ? number : (value === null || number === null ? null : value + number);
        }
      }
      if (statement.kind === 'call') {
        const fn = program.function(statement.callee);
        if (program.sources.includes(statement.callee)) {
          taint = 1 << program.sourceRows.indexOf(statement.row);
        } else if (program.sinks.includes(statement.callee)) {
          for (let k = 0; k < program.sourceRows.length; k++) {
            if (((taint >> k) & 1) && !hasPair(this.happened, k, statement.row)) {
              this.happened.push([k, statement.row]);
            }
          }
          taint = 0;
        } else if (program.sanitisers.includes(statement.callee)) {
          taint = 0;
        } else if (fn !== null) {
          this.depth += 1;
          if (this.depth > 20) {
            throw new Error('recursion is not supported');
          }
          const args = statement.operands.map((operand) => this.read(operand));
          for (let k = 0; k < fn.params.length; k++) {
            [this.value[fn.params[k]], this.taint[fn.params[k]]] = args[k];
          }
          this.table.setText(fn.headerRow, this.ran, '✓');
          this.block(fn.body);
          this.table.setText(fn.returnRow, this.ran, '✓');
          value = this.value[fn.result];
          taint = this.taint[fn.result];
          this.depth -= 1;
        }
      }
      if (statement.target !== -1) {
        this.value[statement.target] = value;
        this.taint[statement.target] = taint;
      }
    }
  }
}

export function run(input: Input, t: Tracer): void {
  t.legend('target', 'Tainted');
  t.legend('done', 'Clean');
  t.legend('path', 'On a reported flow');
  t.legend('visited', 'Did not happen in the run');
  const program = new Program(input);
  const table = t.table('code', program.labels, [...program.variables, 'ran']);
  const flows = t.table('flows', [], ['steps', 'in the run']);
  const analysis = new StaticAnalysis(program, table, flows, t);
  analysis.block(program.body);
  if (analysis.found.length === 0) {
    t.note('No tainted value reaches a sink on any path through the program');
  }
  t.note('Now one real run of the program, to see which lines execute and what the sinks really receive');
  const real = new Run(program, table);
  real.block(program.body);
  let confirmed = 0;
  for (let k = 0; k < analysis.found.length; k++) {
    const [label, row] = analysis.found[k];
    if (hasPair(real.happened, label, row)) {
      confirmed += 1;
      flows.setText(k, 1, 'yes');
      flows.mark(k, 1, 'target');
    } else {
      flows.setText(k, 1, 'no');
      flows.mark(k, 1, 'visited');
    }
  }
  t.set('flows reported', analysis.found.length);
  t.set('flows in the run', confirmed);
  if (confirmed < analysis.found.length) {
    t.note('A reported flow did not happen: the analysis follows both arms of every branch, whatever the '
      + 'condition says. It may raise a false alarm, but it does not miss a flow');
  }
}
