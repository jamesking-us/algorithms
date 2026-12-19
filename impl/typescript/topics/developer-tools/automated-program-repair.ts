// Automated program repair by generate and validate: run the tests and record which lines each one
// executes, rank the lines by how much more often they run in failing tests than in passing ones, then try
// small changes at the most suspicious lines (another operator, a constant moved by one) and keep the first
// changed program that passes every test.
import type { TracedGrid, Tracer } from '#algoviz';

const WHEN = 0; // the columns of the program table
const RESULT = 1;
const LEFT = 2;
const OP = 3;
const RIGHT = 4;
const SWAPS = new Map<string, string[]>([['<', ['<=', '>=']], ['<=', ['<', '>']], ['>', ['>=', '<=']],
  ['>=', ['>', '<']], ['==', ['!=']], ['!=', ['==']], ['+', ['-']], ['-', ['+']], ['*', ['+']]]);

/** Constants are written as digits, perhaps with a minus sign; anything else names a variable. */
function isNumber(text: string): boolean {
  return text[0] === '-' || (text[0] >= '0' && text[0] <= '9');
}

/** Run the program on one input. Each line is [when, result, left, op, right]: it sets `result` to
 * `left op right`, but only if `when` is empty, names a variable that is not 0, or is "!" and a
 * variable that is 0. Returns the last value assigned and, for every line, whether it ran. */
function execute(program: string[][], names: string[], args: number[]): [number, boolean[]] {
  const values = new Map<string, number>();
  for (let k = 0; k < Math.min(names.length, args.length); k++) {
    values.set(names[k], args[k]);
  }

  const value = (text: string): number => (isNumber(text) ? Number(text) : values.get(text) ?? 0);

  let last = 0;
  const ran: boolean[] = [];
  for (const line of program) {
    const when = line[WHEN];
    if (when !== '' && (when[0] === '!' ? value(when.slice(1)) !== 0 : value(when) === 0)) {
      ran.push(false);
      continue;
    }
    ran.push(true);
    const left = value(line[LEFT]);
    const right = value(line[RIGHT]);
    const op = line[OP];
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
    values.set(line[RESULT], last);
  }
  return [last, ran];
}

/** The Tarantula score of a line, in percent: the share of the failing tests that run it, against
 * that share plus the share of the passing tests that run it. 0 if no failing test runs the line. */
function suspiciousness(failedHere: number, failed: number, passedHere: number, passed: number): number {
  if (failedHere === 0) {
    return 0;
  }
  if (passedHere === 0) {
    return 100;
  }
  return Math.floor((100 * failedHere * passed) / (failedHere * passed + passedHere * failed));
}

/** Every small change to try on one line, as (column, new text): the operator replaced by each of
 * its near relatives, then each constant moved up and down by one. */
function patchesAt(line: string[]): [number, string][] {
  const changes: [number, string][] = (SWAPS.get(line[OP]) ?? []).map((other) => [OP, other]);
  for (const column of [LEFT, RIGHT]) {
    if (isNumber(line[column])) {
      changes.push([column, String(Number(line[column]) + 1)]);
      changes.push([column, String(Number(line[column]) - 1)]);
    }
  }
  return changes;
}

interface Test {
  args: number[];
  expect: number;
}

/** The number of the first test the program fails, or -1 if it passes them all. */
function firstFailure(program: string[][], names: string[], tests: Test[]): number {
  for (const [k, test] of tests.entries()) {
    if (execute(program, names, test.args)[0] !== test.expect) {
      return k;
    }
  }
  return -1;
}

/** Run every test, record the lines it executes, and score each line. Returns the scores. */
function localise(program: string[][], names: string[], tests: Test[], spectrum: TracedGrid): number[] {
  let failed = 0;
  const failedHere = new Array<number>(program.length).fill(0);
  const passedHere = new Array<number>(program.length).fill(0);
  for (const [k, test] of tests.entries()) {
    const [result, ran] = execute(program, names, test.args);
    const fails = result !== test.expect;
    failed += fails ? 1 : 0;
    spectrum.setText(0, k, fails ? 'fail' : 'pass');
    spectrum.mark(0, k, fails ? 'target' : 'done');
    for (let at = 0; at < program.length; at++) {
      if (ran[at]) {
        spectrum.setText(at + 1, k, 'ran');
        if (fails) {
          failedHere[at] += 1;
        } else {
          passedHere[at] += 1;
        }
      }
    }
  }
  const scores: number[] = [];
  for (let at = 0; at < program.length; at++) {
    scores.push(suspiciousness(failedHere[at], failed, passedHere[at], tests.length - failed));
    spectrum.set(at + 1, tests.length, scores[at]);
  }
  return scores;
}

/** The lines some failing test runs, most suspicious first; equal scores keep the order of the program. */
function bySuspicion(scores: number[]): number[] {
  const order = [...scores.keys()].filter((at) => scores[at] > 0);
  for (let i = 1; i < order.length; i++) { // insertion sort: stable, and the list is short
    let j = i;
    while (j > 0 && scores[order[j - 1]] < scores[order[j]]) {
      [order[j - 1], order[j]] = [order[j], order[j - 1]];
      j -= 1;
    }
  }
  return order;
}

/** Try the changes line by line in order of suspicion; validate each by running the tests. The first
 * change that passes them all is left in the program and returned as (line, column, new text). */
function repair(program: string[][], names: string[], tests: Test[], scores: number[], code: TracedGrid,
  spectrum: TracedGrid, tried: TracedGrid, t: Tracer): [number, number, string] | null {
  let attempts = 0;
  for (const at of bySuspicion(scores)) {
    spectrum.mark(at + 1, tests.length, 'pivot');
    for (const [column, text] of patchesAt(program[at])) {
      const original = program[at][column];
      program[at][column] = text; // make the candidate
      code.setText(at, column, text);
      code.mark(at, column, 'pivot');
      attempts += 1;
      const row = tried.addRow(`${attempts}: line ${at + 1}, ${original} to ${text}`);
      const failed = firstFailure(program, names, tests);
      const last = failed < 0 ? tests.length - 1 : failed;
      for (let k = 0; k < last + 1; k++) { // a run stops at the first failing test
        tried.setText(row, k, k === failed ? 'fail' : 'pass');
      }
      t.set('candidates', attempts);
      if (failed < 0) {
        tried.setText(row, tests.length, 'keep');
        tried.mark(row, tests.length, 'path');
        code.mark(at, column, 'path');
        return [at, column, text];
      }
      tried.setText(row, tests.length, 'drop');
      program[at][column] = original; // and put the code back
      code.setText(at, column, original);
      code.mark(at, column, 'idle');
    }
    spectrum.mark(at + 1, tests.length, 'visited');
  }
  return null;
}

function testLabel(test: Test): string {
  return `f(${test.args.map((a) => String(a)).join(', ')}) = ${test.expect}`;
}

interface Input {
  program: string[][];
  inputs: string[];
  tests: Test[];
  held_out: Test[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('target', 'Failing');
  t.legend('done', 'Passing');
  t.legend('pivot', 'Being changed');
  t.legend('visited', 'No fix here');
  t.legend('path', 'Patch');
  const program = input.program.map((line) => [...line]);
  const names = input.inputs;
  const tests = input.tests;
  const heldOut = input.held_out;
  const lines = program.map((_, at) => `line ${at + 1}`);
  const code = t.table('program', lines, ['when', 'result', 'left', 'op', 'right']);
  for (const [at, line] of program.entries()) {
    for (const [column, text] of line.entries()) {
      if (text !== '') {
        code.setText(at, column, text);
      }
    }
  }
  const labels = tests.map((test) => testLabel(test));
  const spectrum = t.table('spectrum', ['verdict', ...lines], [...labels, 'suspicion']);
  const scores = localise(program, names, tests, spectrum);
  if (firstFailure(program, names, tests) < 0) {
    t.note(`The program passes all ${tests.length} tests: there is nothing to repair`);
    return;
  }
  t.note('Lines that failing tests run and passing tests do not are the most suspicious. '
    + 'Try small changes there first');
  const tried = t.table('patches', [], [...labels, 'verdict']);
  const patch = repair(program, names, tests, scores, code, spectrum, tried, t);
  if (patch === null) {
    t.note('No single small change passes every test: the fix is outside what this search can try');
    return;
  }
  const [at, column, text] = patch;
  t.note(`Line ${at + 1} with ${input.program[at][column]} changed to ${text} passes all ${tests.length} tests`);
  for (const test of heldOut) {
    const result = execute(program, names, test.args)[0];
    if (result !== test.expect) {
      t.note(`But on a test that was held back, ${testLabel(test)}, the patched program gives ${result}: `
        + 'the patch fits the tests, not the intent');
      return;
    }
  }
  if (heldOut.length > 0) {
    const count = heldOut.length;
    t.note(`It also passes the ${count} ${count === 1 ? 'test' : 'tests'} that ${count === 1 ? 'was' : 'were'} `
      + 'held back');
  }
}
