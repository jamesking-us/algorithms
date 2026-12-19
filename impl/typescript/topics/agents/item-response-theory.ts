// Item response theory, one-parameter (Rasch) model: every system has an ability and every task a
// difficulty, on one scale, and the chance that a system passes a task is sigmoid(ability - difficulty).
// Fit both sets of numbers to a pass/fail matrix by gradient ascent on the log likelihood, then sort the
// matrix by them. A system is judged by which tasks it passed, not only by how many, so systems that ran
// different tasks can be compared. The matrix is invented; the fit is real.
import { fmath, type TracedGrid, type TracedPlot, type Tracer } from '#algoviz';

const NOT_RUN = -1; // a cell of the matrix for a task the system was not given
const RATE = 0.2;
const EPOCHS = 400;
const LIMIT = 5.0; // abilities and difficulties are kept within -LIMIT..LIMIT
const SHOWN = [1, 2, 5, 10, 20, 50, 100, 200, 400]; // the epochs after which the table is brought up to date
const SURPRISE = 0.8; // a result is surprising when the model gave it less than 1 - SURPRISE

/** The number to two decimal places, written the same way in every language. */
function decimal(value: number): string {
  const hundredths = Math.trunc(Math.abs(value) * 100.0 + 0.5);
  const text =
    String(Math.floor(hundredths / 100)) +
    '.' +
    String(Math.floor((hundredths % 100) / 10)) +
    String(hundredths % 10);
  return value < 0.0 && hundredths > 0 ? '-' + text : text;
}

function clamp(value: number): number {
  if (value > LIMIT) {
    return LIMIT;
  }
  if (value < -LIMIT) {
    return -LIMIT;
  }
  return value;
}

/** The log of the probability the model gives to the whole matrix: the sum, over every result, of
 * the log of the probability it gave to what happened. */
function logLikelihood(results: number[][], ability: number[], difficulty: number[]): number {
  let total = 0.0;
  for (let s = 0; s < ability.length; s++) {
    for (let k = 0; k < difficulty.length; k++) {
      if (results[s][k] === NOT_RUN) {
        continue;
      }
      const z = ability[s] - difficulty[k];
      const margin = results[s][k] === 1 ? z : -z;
      total -= fmath.log(1.0 + fmath.exp(-margin));
    }
  }
  return total;
}

/** One step of gradient ascent. The slope of the log likelihood in an ability is the system's
 * passes minus the passes the model expected of it; in a difficulty it is the same for the task with
 * the sign turned round. */
function step(results: number[][], ability: number[], difficulty: number[]): void {
  const slopeAbility = new Array<number>(ability.length).fill(0.0);
  const slopeDifficulty = new Array<number>(difficulty.length).fill(0.0);
  for (let s = 0; s < ability.length; s++) {
    for (let k = 0; k < difficulty.length; k++) {
      if (results[s][k] === NOT_RUN) {
        continue;
      }
      const error = results[s][k] - fmath.sigmoid(ability[s] - difficulty[k]);
      slopeAbility[s] += error;
      slopeDifficulty[k] -= error;
    }
  }
  for (let s = 0; s < ability.length; s++) {
    ability[s] = clamp(ability[s] + RATE * slopeAbility[s]);
  }
  for (let k = 0; k < difficulty.length; k++) {
    difficulty[k] = clamp(difficulty[k] + RATE * slopeDifficulty[k]);
  }
}

/** Fit abilities and difficulties, both starting at zero. Return them. */
function fit(results: number[][], table: TracedGrid, chart: TracedPlot, t: Tracer): [number[], number[]] {
  const systems = results.length;
  const tasks = results[0].length;
  const ability = new Array<number>(systems).fill(0.0);
  const difficulty = new Array<number>(tasks).fill(0.0);
  chart.add('log likelihood', 0, logLikelihood(results, ability, difficulty));
  let shown = 0;
  for (let epoch = 1; epoch <= EPOCHS; epoch++) {
    step(results, ability, difficulty);
    if (epoch <= 10 || epoch % 20 === 0) {
      chart.add('log likelihood', epoch, logLikelihood(results, ability, difficulty));
    }
    if (shown < SHOWN.length && epoch === SHOWN[shown]) {
      shown += 1;
      t.set('epoch', epoch);
      for (let s = 0; s < systems; s++) {
        table.setReal(s, tasks + 1, rounded(ability[s]));
      }
      for (let k = 0; k < tasks; k++) {
        table.setReal(systems, k, rounded(difficulty[k]));
      }
    }
  }
  return [ability, difficulty];
}

/** The value to two decimal places, for a cell. */
function rounded(value: number): number {
  const hundredths = Math.trunc(Math.abs(value) * 100.0 + 0.5);
  return value < 0.0 ? -hundredths / 100.0 : hundredths / 100.0;
}

/** How badly task k fits: the squared surprises of its results, divided by what the model expects
 * them to add up to. About 1 is what the model predicts; well above it means the task's results go
 * against the order the other tasks agree on. */
function misfit(results: number[][], ability: number[], difficulty: number[], k: number): number {
  let surprise = 0.0;
  let expected = 0.0;
  for (let s = 0; s < ability.length; s++) {
    if (results[s][k] === NOT_RUN) {
      continue;
    }
    const p = fmath.sigmoid(ability[s] - difficulty[k]);
    surprise += (results[s][k] - p) * (results[s][k] - p);
    expected += p * (1.0 - p);
  }
  return expected > 0.0 ? surprise / expected : 0.0;
}

/** Positions in order of value, largest first; of two equal ones the earlier position first. */
function descending(values: number[]): number[] {
  const order: number[] = [];
  for (let i = 0; i < values.length; i++) {
    let place = order.length;
    while (place > 0 && values[order[place - 1]] < values[i]) {
      place -= 1;
    }
    order.splice(place, 0, i);
  }
  return order;
}

/** '1' is a pass, '0' a fail and '.' a task the system was not given. */
function readMatrix(rows: string[]): number[][] {
  return rows.map((row) => [...row].map((ch) => (ch === '1' ? 1 : ch === '0' ? 0 : NOT_RUN)));
}

/** The matrix as table rows in the given order, with a spare column for the abilities and a spare
 * row for the difficulties. */
function cells(results: number[][], systemOrder: number[], taskOrder: number[]): (number | null)[][] {
  const rows: (number | null)[][] = [];
  for (const s of systemOrder) {
    const row: (number | null)[] = taskOrder.map((k) => (results[s][k] === NOT_RUN ? null : results[s][k]));
    rows.push([...row, null, null]);
  }
  rows.push(new Array<null>(taskOrder.length + 2).fill(null));
  return rows;
}

interface Input {
  systems: string[];
  matrix: string[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Pass');
  t.legend('target', 'Surprising result');
  t.legend('frontier', 'Stopped at the limit');
  t.legend('pivot', 'Fits badly');
  const names = input.systems;
  const results = readMatrix(input.matrix);
  const systems = results.length;
  const tasks = results[0].length;
  const taskNames = Array.from({ length: tasks }, (_, k) => `t${k + 1}`);
  const table = t.grid('results', {
    values: cells(
      results,
      Array.from({ length: systems }, (_, s) => s),
      Array.from({ length: tasks }, (_, k) => k),
    ),
    row_labels: [...names, 'difficulty'],
    col_labels: [...taskNames, 'passed', 'ability'],
  });
  const passed = new Array<number>(systems).fill(0);
  const given = new Array<number>(systems).fill(0);
  for (let s = 0; s < systems; s++) {
    for (let k = 0; k < tasks; k++) {
      if (results[s][k] !== NOT_RUN) {
        given[s] += 1;
        passed[s] += results[s][k];
      }
    }
    table.setText(s, tasks, `${passed[s]}/${given[s]}`);
  }
  const chart = t.plot('log likelihood', ['log likelihood'], 'epoch', 'log likelihood');
  const [ability, difficulty] = fit(results, table, chart, t);

  // The same matrix, strongest system at the top and easiest task on the left.
  const systemOrder = descending(ability);
  const taskOrder = descending(difficulty.map((d) => -d));
  const ordered = t.grid('sorted', {
    values: [...cells(results, systemOrder, taskOrder), new Array<null>(tasks + 2).fill(null)],
    row_labels: [...systemOrder.map((s) => names[s]), 'difficulty', 'misfit'],
    col_labels: [...taskOrder.map((k) => taskNames[k]), 'passed', 'ability'],
  });
  const stopped: string[] = [];
  for (let r = 0; r < systems; r++) {
    const s = systemOrder[r];
    ordered.setText(r, tasks, `${passed[s]}/${given[s]}`);
    ordered.setReal(r, tasks + 1, rounded(ability[s]));
    if (ability[s] >= LIMIT || ability[s] <= -LIMIT) {
      ordered.mark(r, tasks + 1, 'frontier');
      stopped.push(names[s]);
    }
    for (let c = 0; c < tasks; c++) {
      const k = taskOrder[c];
      if (results[s][k] === NOT_RUN) {
        continue;
      }
      const p = fmath.sigmoid(ability[s] - difficulty[k]);
      if ((results[s][k] === 1 && p < 1.0 - SURPRISE) || (results[s][k] === 0 && p > SURPRISE)) {
        ordered.mark(r, c, 'target');
      } else if (results[s][k] === 1) {
        ordered.mark(r, c, 'done');
      }
    }
  }
  let worst = -1; // the column of the task that fits worst
  let worstFit = 0.0;
  for (let c = 0; c < tasks; c++) {
    const k = taskOrder[c];
    ordered.setReal(systems, c, rounded(difficulty[k]));
    if (difficulty[k] >= LIMIT || difficulty[k] <= -LIMIT) {
      ordered.mark(systems, c, 'frontier');
      stopped.push(taskNames[k]);
    }
    const fitK = misfit(results, ability, difficulty, k);
    ordered.setReal(systems + 1, c, rounded(fitK));
    if (fitK > worstFit) {
      worst = c;
      worstFit = fitK;
    }
  }
  t.set('log likelihood', rounded(logLikelihood(results, ability, difficulty)));
  if (stopped.length > 0) {
    t.note(
      `No finite value fits ${stopped.join(', ')}: every result there is the same, so the likelihood ` +
        `keeps rising as the estimate runs off, and the fit stops it at the limit of ${decimal(LIMIT)}`,
    );
  }
  if (worstFit > 2.0) {
    ordered.mark(systems + 1, worst, 'pivot');
    t.note(
      `${taskNames[taskOrder[worst]]} fits badly (misfit ${decimal(worstFit)}): its passes and fails run against ` +
        'the order the other tasks agree on, which is what a wrong answer key or a broken grader looks like',
    );
  }
  // Two systems with the same raw score that the model ranks furthest apart.
  let first = -1;
  let second = -1;
  let gap = 0.5;
  for (let a = 0; a < systems; a++) {
    for (let b = 0; b < systems; b++) {
      if (passed[a] === passed[b] && given[a] === given[b] && ability[a] - ability[b] > gap) {
        first = a;
        second = b;
        gap = ability[a] - ability[b];
      }
    }
  }
  if (first >= 0) {
    t.note(
      `${names[first]} and ${names[second]} both passed ${passed[first]} of ${given[first]} tasks, but ` +
        `${names[first]} was given harder ones: ability ${decimal(ability[first])} against ` +
        `${decimal(ability[second])}`,
    );
  }
}
