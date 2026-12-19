// Mutation testing: to find out how good a test suite is, break the code on purpose and see whether the
// tests notice. Each mutant is the function with one small change: one operator swapped or one constant
// moved by one. A mutant is killed if some test fails on it, and survives if every test still passes; the
// share of mutants killed is the mutation score.
import type { TracedGrid, Tracer } from '#algoviz';

const RESULT = 0; // the columns of the program table
const LEFT = 1;
const OP = 2;
const RIGHT = 3;
const ELSE = 4;
const SWAPS = new Map<string, string[]>([
  ['<', ['<=', '>=']],
  ['<=', ['<', '>']],
  ['>', ['>=', '<=']],
  ['>=', ['>', '<']],
  ['==', ['!=']],
  ['!=', ['==']],
  ['+', ['-']],
  ['-', ['+']],
  ['*', ['+']],
]);

interface Test {
  args: number[];
  expect: number;
}

/** Constants are written as digits, perhaps with a minus sign; anything else names a variable. */
function isNumber(text: string): boolean {
  return text[0] === '-' || ('0' <= text[0] && text[0] <= '9');
}

/** Run the program on one input. Each line is [result, left, op, right] or, for a choice,
 * [result, condition, "?", if true, if false]. The value of the last line is returned. */
function evaluate(program: string[][], names: string[], args: number[]): number {
  const values = new Map<string, number>(names.map((name, k) => [name, args[k]]));

  const value = (text: string): number => (isNumber(text) ? Number.parseInt(text, 10) : values.get(text)!);

  let last = 0;
  for (const line of program) {
    const left = value(line[LEFT]);
    const op = line[OP];
    if (op === '?') {
      last = left !== 0 ? value(line[RIGHT]) : value(line[ELSE]);
    } else {
      const right = value(line[RIGHT]);
      if (op === '+') {
        last = left + right;
      } else if (op === '-') {
        last = left - right;
      } else if (op === '*') {
        last = left * right;
      } else if (op === '<') {
        last = left < right ? 1 : 0;
      } else if (op === '<=') {
        last = left <= right ? 1 : 0;
      } else if (op === '>') {
        last = left > right ? 1 : 0;
      } else if (op === '>=') {
        last = left >= right ? 1 : 0;
      } else if (op === '==') {
        last = left === right ? 1 : 0;
      } else {
        last = left !== right ? 1 : 0;
      }
    }
    values.set(line[RESULT], last);
  }
  return last;
}

/** Every single change to try, as [line, column, new text]: each operator replaced by its near
 * relatives, and each constant moved up and down by one. */
function mutations(program: string[][]): [number, number, string][] {
  const changes: [number, number, string][] = [];
  program.forEach((line, at) => {
    for (const other of SWAPS.get(line[OP]) ?? []) {
      changes.push([at, OP, other]);
    }
    for (let column = LEFT; column < line.length; column++) {
      if (column !== OP && isNumber(line[column])) {
        changes.push([at, column, String(Number.parseInt(line[column], 10) + 1)]);
        changes.push([at, column, String(Number.parseInt(line[column], 10) - 1)]);
      }
    }
  });
  return changes;
}

/** The number of the first test the program fails, or -1 if it passes them all. */
function firstFailure(program: string[][], names: string[], tests: Test[]): number {
  for (let k = 0; k < tests.length; k++) {
    if (evaluate(program, names, tests[k].args) !== tests[k].expect) {
      return k;
    }
  }
  return -1;
}

/** Run the suite on every mutant. Return how many were killed and how many there were. */
function mutationScore(
  program: string[][],
  names: string[],
  tests: Test[],
  code: TracedGrid,
  results: TracedGrid,
  t: Tracer,
): [number, number] {
  let killed = 0;
  const changes = mutations(program);
  for (let number = 0; number < changes.length; number++) {
    const [at, column, text] = changes[number];
    const original = program[at][column];
    program[at][column] = text; // make the mutant
    code.setText(at, column, text);
    code.mark(at, column, 'pivot');
    const row = results.addRow(`${number + 1}: line ${at + 1}, ${original} to ${text}`);
    const failed = firstFailure(program, names, tests);
    const last = failed < 0 ? tests.length - 1 : failed;
    for (let k = 0; k <= last; k++) {
      // a run stops at the first failing test
      results.setText(row, k, k === failed ? 'fail' : 'pass');
    }
    if (failed >= 0) {
      killed += 1;
      results.setText(row, tests.length, 'dead');
      results.mark(row, tests.length, 'done');
    } else {
      results.setText(row, tests.length, 'live');
      results.mark(row, tests.length, 'rejected');
    }
    program[at][column] = original; // and put the code back
    code.setText(at, column, original);
    code.mark(at, column, 'idle');
    t.set('killed', `${killed} of ${number + 1}`);
  }
  return [killed, changes.length];
}

interface Input {
  program: string[][];
  inputs: string[];
  tests: Test[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Killed');
  t.legend('rejected', 'Survived');
  t.legend('pivot', 'Mutated');
  const program = input.program;
  const names = input.inputs;
  const tests = input.tests;
  const code = t.table(
    'program',
    program.map((_, at) => String(at + 1)),
    ['result', 'left', 'op', 'right', 'else'],
  );
  program.forEach((line, at) => {
    line.forEach((text, column) => code.setText(at, column, text));
  });
  const labels = tests.map((test) => `f(${test.args.join(', ')}) = ${test.expect}`);
  const results = t.table('mutants', [], [...labels, 'verdict']);
  const failed = firstFailure(program, names, tests);
  if (failed >= 0) {
    t.note(
      `The unchanged program fails test ${failed + 1} (${labels[failed]}): ` +
        'the suite must pass before mutants mean anything',
    );
    return;
  }
  t.note(`The unchanged program passes all ${tests.length} tests. Now change it, one small thing at a time`);
  const [killed, total] = mutationScore(program, names, tests, code, results, t);
  if (total === 0) {
    t.note('There is nothing to mutate in this program');
  } else if (killed === total) {
    t.note(`All ${total} mutants are killed: every small change to the code makes some test fail`);
  } else {
    const alive = total - killed;
    t.note(
      `Mutation score ${killed} of ${total}: ${alive} ${alive === 1 ? 'mutant survives' : 'mutants survive'}, ` +
        `so the tests would not notice ${alive === 1 ? 'that change' : 'those changes'} to the code`,
    );
  }
}
