// False discovery control: a new version is compared with the old one on many metrics at once, and each
// comparison gives a p-value. Testing every one at 0.05 finds differences that are not there; Bonferroni
// divides the threshold by the number of tests and misses real ones; Benjamini-Hochberg sorts the
// p-values and compares the k-th smallest with k times the Bonferroni threshold, which bounds the share
// of false discoveries among what it declares. The pass and fail results are illustrative, made by a
// stated rule from the shared Prng, and which metrics really changed is known only because of that.
import { Prng, type PlaneSpec, type TracedGrid, type TracedPlane, type Tracer } from '#algoviz';

const NAMES = 'ABCDEFGHIJKLMNOPQRST';
const REAL = 0; // the rows of the table
const OLD_ONLY = 1;
const NEW_ONLY = 2;
const P_VALUE = 3;
const RANK = 4;
const PLAIN = 5;
const BONFERRONI = 6;
const HOCHBERG = 7;

/** Illustrative data, not measurements: run both versions on `tasks` tasks for one metric. A task has
 * a difficulty from 0 to 99, and a version passes when its skill, moved up or down by as much as
 * `luck`, is above it; the new version's skill is higher by `lift`. Return how many tasks only the
 * old version passed and how many only the new one. */
function disagreements(tasks: number, skill: number, lift: number, luck: number, prng: Prng): [number, number] {
  let oldOnly = 0;
  let newOnly = 0;
  for (let task = 0; task < tasks; task++) {
    const difficulty = prng.nextInt(100);
    const luckOld = prng.nextInt(2 * luck + 1) - luck;
    const luckNew = prng.nextInt(2 * luck + 1) - luck;
    const old = skill + luckOld > difficulty;
    const fresh = skill + lift + luckNew > difficulty;
    if (old && !fresh) {
      oldOnly += 1;
    } else if (fresh && !old) {
      newOnly += 1;
    }
  }
  return [oldOnly, newOnly];
}

/** The exact two-sided sign test on the tasks where the versions disagree: if neither were better,
 * each disagreement would go either way like a fair coin. The p-value is the chance that a fair coin
 * splits them at least this unevenly. */
function signTest(oldOnly: number, newOnly: number): number {
  const n = oldOnly + newOnly;
  const larger = Math.max(oldOnly, newOnly);
  let term = 1.0;
  for (let i = 0; i < n; i++) {
    term *= 0.5; // the chance of all n going one way
  }
  let tail = 0.0;
  for (let j = n; j > larger - 1; j--) {
    tail += term;
    term = (term * j) / (n - j + 1); // from "j go one way" to "j - 1 go one way"
  }
  return Math.min(2.0 * tail, 1.0);
}

/** The metrics in order of p-value, smallest first; of two equal ones the earlier metric first. */
function byPValue(p: number[]): number[] {
  const order: number[] = [];
  for (let i = 0; i < p.length; i++) {
    let place = order.length;
    while (place > 0 && p[order[place - 1]] > p[i]) {
      place -= 1;
    }
    order.splice(place, 0, i);
  }
  return order;
}

/** Is p at most k times the Bonferroni threshold alpha / m? Written without the division. */
function within(p: number, k: number, m: number, alpha: number): boolean {
  return p * m <= k * alpha;
}

/** The Benjamini-Hochberg step-up: the largest rank k whose p-value is within k times the Bonferroni
 * threshold. Every metric up to that rank is declared, including any that are above their own line.
 * Returns 0 when no rank qualifies. */
function hochbergCutoff(p: number[], order: number[], alpha: number, plane: TracedPlane, points: number[]): number {
  const m = p.length;
  for (let k = m; k > 0; k--) {
    plane.probe(points[order[k - 1]]);
    if (within(p[order[k - 1]], k, m, alpha)) {
      return k;
    }
  }
  return 0;
}

/** Show one method's verdicts. Return how many metrics it declared, how many of those did not
 * really change, and how many real changes it missed. */
function declare(table: TracedGrid, row: number, declared: boolean[], real: number[]): [number, number, number] {
  let found = 0;
  let wrong = 0;
  let missed = 0;
  for (let i = 0; i < declared.length; i++) {
    if (declared[i]) {
      found += 1;
      table.setText(row, i, 'yes');
      if (real[i] === 1) {
        table.mark(row, i, 'done');
      } else {
        wrong += 1;
        table.mark(row, i, 'target');
      }
    } else if (real[i] === 1) {
      missed += 1;
      table.setText(row, i, 'miss');
      table.mark(row, i, 'frontier');
    }
  }
  return [found, wrong, missed];
}

function summary([found, wrong, missed]: [number, number, number]): string {
  return `${found} declared, ${wrong} false, ${missed} missed`;
}

interface Input {
  real: number[];
  given: number[];
  alpha: number;
  plane: PlaneSpec;
  seed: number;
  tasks: number;
  skill: number;
  lift: number;
  luck: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('path', 'Really changed');
  t.legend('done', 'Declared, and real');
  t.legend('target', 'Declared, but nothing changed: a false discovery');
  t.legend('frontier', 'A real change that was missed');
  t.legend('visited', 'Uncorrected line');
  t.legend('tree', 'Bonferroni line');
  t.legend('pivot', 'Benjamini-Hochberg line');
  const real = input.real;
  const given = input.given;
  const m = real.length;
  const alpha = input.alpha / 100.0;
  const names = real.map((_, i) => NAMES[i]);
  const table = t.table(
    'metrics',
    [
      'really changed',
      'only old passes',
      'only new passes',
      'p-value (%)',
      'rank',
      'uncorrected',
      'Bonferroni',
      'Benjamini-Hochberg',
    ],
    names,
  );
  const plane = t.plane('sorted p-values', input.plane);
  const top = plane.yMax();

  // One p-value per metric.
  const prng = new Prng(input.seed);
  const p: number[] = [];
  for (let i = 0; i < m; i++) {
    if (real[i] === 1) {
      table.setText(REAL, i, 'yes');
      table.mark(REAL, i, 'path');
    }
    if (given.length > 0) {
      p.push(given[i] / 10000.0);
    } else {
      const [oldOnly, newOnly] = disagreements(input.tasks, input.skill, real[i] === 1 ? input.lift : 0, input.luck, prng);
      table.set(OLD_ONLY, i, oldOnly);
      table.set(NEW_ONLY, i, newOnly);
      p.push(signTest(oldOnly, newOnly));
    }
    const percent = 100.0 * p[i];
    if (percent < 0.01) {
      table.setText(P_VALUE, i, '<.01');
    } else if (percent < 10.0) {
      table.setReal(P_VALUE, i, Math.trunc(percent * 100.0 + 0.5) / 100.0); // two decimal places
    } else {
      table.set(P_VALUE, i, Math.trunc(percent + 0.5));
    }
  }

  // Sort them, and draw each against its rank with the three lines it may be held to.
  const order = byPValue(p);
  plane.path(
    'uncorrected line',
    [
      [0.0, 100.0 * alpha],
      [m + 1.0, 100.0 * alpha],
    ],
    false,
    'visited',
  );
  plane.path(
    'Bonferroni line',
    [
      [0.0, (100.0 * alpha) / m],
      [m + 1.0, (100.0 * alpha) / m],
    ],
    false,
    'tree',
  );
  plane.path(
    'Benjamini-Hochberg line',
    [
      [0.0, 0.0],
      [m, 100.0 * alpha],
    ],
    false,
    'pivot',
  );
  const points = new Array<number>(m).fill(0);
  let above = 0;
  for (let k = 1; k <= m; k++) {
    const i = order[k - 1];
    table.set(RANK, i, k);
    let height = 100.0 * p[i];
    if (height > top) {
      height = top;
      above += 1;
    }
    points[i] = plane.add(k, height, names[i]);
    if (real[i] === 1) {
      plane.mark(points[i], 'path');
    }
  }
  if (above > 0) {
    t.note(`The ${above} largest p-values are above the top of the chart and sit on its upper edge`);
  }

  const plain = p.map((value) => within(value, m, m, alpha));
  t.set('uncorrected', summary(declare(table, PLAIN, plain, real)));

  const bonferroni = p.map((value) => within(value, 1, m, alpha));
  t.set('Bonferroni', summary(declare(table, BONFERRONI, bonferroni, real)));

  const cutoff = hochbergCutoff(p, order, alpha, plane, points);
  t.set('Benjamini-Hochberg cutoff rank', cutoff);
  const hochberg = new Array<boolean>(m).fill(false);
  let rescued = 0;
  for (let k = 1; k <= cutoff; k++) {
    hochberg[order[k - 1]] = true;
    if (!within(p[order[k - 1]], k, m, alpha)) {
      rescued += 1;
    }
  }
  t.set('Benjamini-Hochberg', summary(declare(table, HOCHBERG, hochberg, real)));
  if (cutoff === 0) {
    t.note(
      'Walking down from the largest p-value, none is under the sloping line at its own rank: ' +
        'Benjamini-Hochberg declares nothing',
    );
  } else if (rescued > 0) {
    t.note(
      `The p-value at rank ${cutoff} is the largest one under the sloping line, so everything up to rank ` +
        `${cutoff} is declared, including ${rescued} above the line at ${rescued === 1 ? 'its' : 'their'} ` +
        'own rank',
    );
  } else {
    t.note(
      `The p-value at rank ${cutoff} is the largest one under the sloping line, so the ${cutoff} smallest ` +
        'are declared',
    );
  }
}
