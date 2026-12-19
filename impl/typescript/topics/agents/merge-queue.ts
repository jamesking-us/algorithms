// Merge queue: branches written side by side by different agents are merged into main one at a time.
// The queue takes the branch at its head, rebases it on the current main (a conflict if it changes a
// line that main changed after the branch was cut), runs the tests on the rebased result, and merges
// it or sends it back. The agents and the test suite are stand-ins: a branch is a list of line ranges,
// and its test outcome is given by the input.
import type { TracedGrid, TracedList, TracedQueue, Tracer } from '#algoviz';

const BASE = 0; // the columns of the branches table
const TRIES = 1;
const STATE = 2;

/** Process the queue until it is empty. Branches are numbered from 1; changes[b - 1] lists what
 * branch b changes as [file, first line, last line], lines counted from 1. tests[b - 1] is "pass" or
 * "fail" for the branch on its own, and breaksWith[b - 1] names a branch whose presence on main
 * makes this branch's tests fail the first time (0 for none). A branch that is sent back returns
 * to the end of the queue once if `resubmit` is set. Return the branches in the order they were
 * merged, and the final state of every branch: "main" or "out". */
function mergeQueue(
  main: TracedGrid,
  board: TracedGrid,
  queue: TracedQueue<number>,
  merged: TracedList<number>,
  t: Tracer,
  files: string[],
  changes: number[][][],
  tests: string[],
  breaksWith: number[],
  resubmit: boolean,
): [number[], string[]] {
  const n = changes.length;
  let version = 0; // the number of merges main has had
  const mergedAt = new Array<number>(n + 1).fill(0); // the version of main each branch made, 0 while it is not merged
  const base = new Array<number>(n + 1).fill(0); // the version of main each branch was cut from
  const tries = new Array<number>(n + 1).fill(0);
  const state = new Array<string>(n).fill('wait');
  let runs = 0;
  t.set('main version', version);
  for (let b = 1; b <= n; b++) {
    queue.push(b);
    board.set(b - 1, BASE, 0);
    board.setText(b - 1, STATE, 'wait');
  }
  while (!queue.empty()) {
    const b = queue.pop();
    tries[b] += 1;
    board.set(b - 1, TRIES, tries[b]);
    board.mark(b - 1, STATE, 'active');
    // Rebase on main: every line the branch changes must be as it was when the branch was cut.
    let clash = 0;
    for (const [file, lo, hi] of changes[b - 1]) {
      let line = lo;
      while (line <= hi && clash === 0) {
        const owner = main.get(file, line - 1);
        if (owner !== 0 && mergedAt[owner] > base[b]) {
          clash = owner;
          t.note(
            `Merge conflict: B${b} changes line ${line} of ${files[file]}, ` +
              `which B${owner} changed on main after B${b} was cut`,
          );
        }
        line += 1;
      }
      if (clash !== 0) {
        break;
      }
    }
    let passed = false;
    if (clash === 0) {
      // the quality gate: the tests run on the branch as rebased, not as written
      runs += 1;
      t.set('test runs', runs);
      const other = breaksWith[b - 1];
      if (tests[b - 1] !== 'pass') {
        t.note(`The tests of B${b} fail`);
      } else if (other !== 0 && mergedAt[other] > 0 && tries[b] === 1) {
        t.note(`B${b} passed its tests on its own, but on top of B${other} they fail: only testing the rebased result shows it`);
      } else {
        passed = true;
      }
    }
    if (passed) {
      version += 1;
      mergedAt[b] = version;
      for (const [file, lo, hi] of changes[b - 1]) {
        for (let line = lo; line <= hi; line++) {
          main.set(file, line - 1, b);
        }
      }
      merged.append(b);
      t.set('main version', version);
      state[b - 1] = 'main';
      board.setText(b - 1, STATE, 'main');
      board.mark(b - 1, STATE, 'done');
    } else if (resubmit && tries[b] === 1) {
      // back to its agent, which redoes the work on today's main
      base[b] = version;
      board.set(b - 1, BASE, version);
      board.setText(b - 1, STATE, 'back');
      board.mark(b - 1, STATE, 'frontier');
      queue.push(b);
    } else {
      state[b - 1] = 'out';
      board.setText(b - 1, STATE, 'out');
      board.mark(b - 1, STATE, 'rejected');
    }
  }
  return [merged.toArray(), state];
}

/** A branch and what it changes, as a row heading: "B2: api.py 4-7". */
function describe(b: number, changes: number[][], files: string[]): string {
  return `B${b}: ` + changes.map(([file, lo, hi]) => `${files[file]} ${lo}-${hi}`).join(', ');
}

interface Branch {
  changes: number[][];
  tests: string;
  breaks_with: number;
}

interface Input {
  files: string[];
  branches: Branch[];
  lines: number;
  resubmit: boolean;
}

export function run(input: Input, t: Tracer): void {
  t.legend('active', 'At the head of the queue');
  t.legend('done', 'Merged');
  t.legend('frontier', 'Sent back');
  t.legend('rejected', 'Dropped');
  const files = input.files;
  const branches = input.branches;
  const n = branches.length;
  const main = t.table(
    'main',
    files,
    Array.from({ length: input.lines }, (_, k) => String(k + 1)),
  );
  const board = t.table(
    'branches',
    branches.map((branch, b) => describe(b + 1, branch.changes, files)),
    ['base', 'tries', 'state'],
  );
  const queue = t.queue('queue');
  const merged = t.list('merged');
  const [order] = mergeQueue(
    main,
    board,
    queue,
    merged,
    t,
    files,
    branches.map((branch) => branch.changes),
    branches.map((branch) => branch.tests),
    branches.map((branch) => branch.breaks_with),
    input.resubmit,
  );
  let turns = 0;
  for (let b = 0; b < n; b++) {
    turns += board.value(b, TRIES);
  }
  t.note(`${order.length} of ${n} branches are on main, after ${turns} turns at the head of the queue`);
}
