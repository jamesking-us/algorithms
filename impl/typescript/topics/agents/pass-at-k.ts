// pass@k and pass^k: run every task of an eval several times and ask two questions of the first k
// attempts. pass@k is the share of tasks where at least one of them passed; pass^k is the share where
// all of them passed. As k grows the first can only climb and the second can only fall.
import { Prng, type TracedGrid, type Tracer } from '#algoviz';

/** A stand-in for running an agent: attempt j at task i passes with probability rates[i] percent.
 * Fill the grid, one row per task, and return the outcomes. */
function noisyAttempts(rates: number[], attempts: number, prng: Prng, grid: TracedGrid): boolean[][] {
  const outcomes: boolean[][] = [];
  for (let task = 0; task < rates.length; task++) {
    const row: boolean[] = [];
    for (let attempt = 0; attempt < attempts; attempt++) {
      const passed = prng.nextInt(100) < rates[task];
      grid.set(task, attempt, passed ? 1 : 0);
      grid.mark(task, attempt, passed ? 'done' : 'rejected');
      row.push(passed);
    }
    outcomes.push(row);
  }
  return outcomes;
}

/** How many of the flags are true. */
function count(flags: boolean[]): number {
  let total = 0;
  for (const flag of flags) {
    if (flag) {
      total += 1;
    }
  }
  return total;
}

/** For k = 1 .. the number of attempts, count the tasks with at least one pass among their first k
 * attempts, and the tasks whose first k attempts all passed. Return the two lists of counts. */
function passCurves(grid: TracedGrid, t: Tracer): [number[], number[]] {
  const tasks = grid.rows();
  const attempts = grid.cols();
  const byK = t.table(
    'tasks counted',
    ['pass@k', 'pass^k'],
    Array.from({ length: attempts }, (_, j) => `k=${j + 1}`),
  );
  const chart = t.plot('share of tasks', ['pass@k', 'pass^k'], 'k', 'share of tasks');
  const anyPassed = new Array<boolean>(tasks).fill(false); // so far, over attempts 1..k
  const allPassed = new Array<boolean>(tasks).fill(true);
  const atLeastOne: number[] = [];
  const everyTime: number[] = [];
  for (let k = 1; k <= attempts; k++) {
    t.set('k', k);
    for (let task = 0; task < tasks; task++) {
      const passed = grid.get(task, k - 1) === 1;
      anyPassed[task] = anyPassed[task] || passed;
      allPassed[task] = allPassed[task] && passed;
    }
    const some = count(anyPassed);
    const every = count(allPassed);
    byK.set(0, k - 1, some);
    byK.set(1, k - 1, every);
    chart.add('pass@k', k, some / tasks);
    chart.add('pass^k', k, every / tasks);
    atLeastOne.push(some);
    everyTime.push(every);
  }
  return [atLeastOne, everyTime];
}

interface Input {
  rates: number[];
  attempts: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Pass');
  t.legend('rejected', 'Fail');
  const rates = input.rates;
  const attempts = input.attempts;
  const grid = t.table(
    'attempts',
    rates.map((_, i) => `task ${i + 1}`),
    Array.from({ length: attempts }, (_, j) => String(j + 1)),
  );
  noisyAttempts(rates, attempts, new Prng(input.seed), grid);
  const [atLeastOne, everyTime] = passCurves(grid, t);
  const tasks = rates.length;
  t.note(
    `With one attempt ${atLeastOne[0]} of ${tasks} tasks pass. With ${attempts} attempts, ` +
      `${atLeastOne[atLeastOne.length - 1]} pass at least once (pass@${attempts}) and ` +
      `${everyTime[everyTime.length - 1]} pass every time (pass^${attempts})`,
  );
}
