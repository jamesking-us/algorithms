// k-fold cross-validation: estimate how well a model will do on new data, using only the data you have.
//
// The points are dealt into k folds. Each fold in turn is held out: the model is fitted to the other k - 1 folds and
// its error measured on the fold it never saw. The k errors are averaged. Here this chooses a polynomial's degree,
// and the choice is then checked against points held back from the start. A second mode shows leakage: choosing
// features with all the data before splitting it lets the held-out folds influence the model they are meant to test.
import { Prng, fmath, type PlaneSpec, type TracedGrid, type TracedPlane, type Tracer } from '#algoviz';

const RIDGE = 1e-6; // added to the diagonal so a fit with fewer points than coefficients still has one answer
const CURVE = 41; // a fitted curve is drawn through this many points

/** Gaussian elimination with partial pivoting (the first of equal pivots wins). */
function solve(matrix: number[][], right: number[]): number[] {
  const n = right.length;
  const a = matrix.map((row, r) => [...row, right[r]]);
  for (let col = 0; col < n; col++) {
    let pivot = col;
    for (let r = col + 1; r < n; r++) {
      if (Math.abs(a[r][col]) > Math.abs(a[pivot][col])) {
        pivot = r;
      }
    }
    [a[col], a[pivot]] = [a[pivot], a[col]];
    for (let r = col + 1; r < n; r++) {
      const factor = a[r][col] / a[col][col];
      for (let c = col; c < n + 1; c++) {
        a[r][c] -= factor * a[col][c];
      }
    }
  }
  const solution = new Array<number>(n).fill(0.0);
  for (let r = n - 1; r >= 0; r--) {
    let total = a[r][n];
    for (let c = r + 1; c < n; c++) {
      total -= a[r][c] * solution[c];
    }
    solution[r] = total / a[r][r];
  }
  return solution;
}

/** The coefficients minimising the squared error, from the normal equations (XᵀX + ridge·I) w = Xᵀy. */
function leastSquares(rows: number[][], targets: number[]): number[] {
  const size = rows[0].length;
  const matrix: number[][] = [];
  for (let i = 0; i < size; i++) {
    matrix.push(new Array<number>(size).fill(0.0));
  }
  const right = new Array<number>(size).fill(0.0);
  for (let k = 0; k < rows.length; k++) {
    for (let i = 0; i < size; i++) {
      right[i] += rows[k][i] * targets[k];
      for (let j = 0; j < size; j++) {
        matrix[i][j] += rows[k][i] * rows[k][j];
      }
    }
  }
  for (let i = 0; i < size; i++) {
    matrix[i][i] += RIDGE;
  }
  return solve(matrix, right);
}

function powers(x: number, degree: number): number[] {
  const row = [1.0];
  for (let d = 0; d < degree; d++) {
    row.push(row[row.length - 1] * x);
  }
  return row;
}

/** Horner's rule. */
function evaluate(coefficients: number[], x: number): number {
  let total = 0.0;
  for (let k = coefficients.length - 1; k >= 0; k--) {
    total = total * x + coefficients[k];
  }
  return total;
}

function squareError(coefficients: number[], xs: number[], ys: number[], members: number[]): number {
  let total = 0.0;
  for (const k of members) {
    const miss = evaluate(coefficients, xs[k]) - ys[k];
    total += miss * miss;
  }
  return total / members.length;
}

function fit(xs: number[], ys: number[], members: number[], degree: number): number[] {
  return leastSquares(
    members.map((k) => powers(xs[k], degree)),
    members.map((k) => ys[k]),
  );
}

/** from, from + 1, ..., to - 1, as Python's range. */
function range(from: number, to: number): number[] {
  const result: number[] = [];
  for (let k = from; k < to; k++) {
    result.push(k);
  }
  return result;
}

/** Shuffle the points, then deal them round the folds like cards: fold[k] is point k's fold. */
function deal(prng: Prng, count: number, folds: number): number[] {
  const order = range(0, count);
  prng.shuffle(order);
  const fold = new Array<number>(count).fill(0);
  for (let position = 0; position < count; position++) {
    fold[order[position]] = position % folds;
  }
  return fold;
}

/** The fitted polynomial across the plane, clipped to its height so a wild fit stays on the picture. */
function curve(coefficients: number[], plane: TracedPlane): [number, number][] {
  const line: [number, number][] = [];
  for (let s = 0; s < CURVE; s++) {
    const x = plane.xMin() + ((plane.xMax() - plane.xMin()) * s) / (CURVE - 1);
    const y = evaluate(coefficients, x);
    line.push([x, y < plane.yMin() ? plane.yMin() : y > plane.yMax() ? plane.yMax() : y]);
  }
  return line;
}

interface Input {
  mode: string;
  seed: number;
  points: number;
  noise: number;
  test: number;
  folds: number;
  repeats: number;
  degrees: number;
  plane: PlaneSpec;
  features: number;
  select: number;
}

function chooseDegree(input: Input, t: Tracer): void {
  const prng = new Prng(input.seed);
  const count = input.points;
  const noise = input.noise;
  const xs: number[] = [];
  const ys: number[] = [];
  for (let k = 0; k < count + input.test; k++) {
    const x = prng.nextDouble() * 2.0 - 1.0;
    xs.push(x);
    ys.push(fmath.sin(3.0 * x) + noise * prng.nextGaussian());
  }
  const training = range(0, count);
  const test = range(count, count + input.test);
  const folds = input.folds;
  const repeats = input.repeats;
  const degrees = input.degrees;
  const detailed = repeats === 1 && folds <= 5;
  t.legend('active', 'Held-out fold');
  t.legend('done', 'Chosen degree');
  t.legend('target', 'Lowest test error');

  const plane = t.plane('data', input.plane);
  const dots = training.map((k) => plane.add(xs[k], ys[k]));
  for (const k of test) {
    plane.mark(plane.add(xs[k], ys[k], null, 'diamond'), 'visited');
  }
  const shuffles: number[][] = [];
  for (let r = 0; r < repeats; r++) {
    shuffles.push(deal(prng, count, folds));
  }
  for (const k of training) {
    plane.group(dots[k], shuffles[0][k]);
  }
  const table = t.table(
    'errors',
    range(0, degrees + 1).map((d) => `degree ${d}`),
    ['training', 'validation', 'test'],
  );
  const names = ['training', 'test', ...range(0, repeats).map((r) => (repeats > 1 ? `validation ${r + 1}` : 'validation'))];
  const chart = t.plot('mean squared error', names, 'degree', 'mean squared error', { logY: true });
  t.set('folds', folds);

  const validation: number[] = [];
  const testErrors: number[] = [];
  for (let degree = 0; degree <= degrees; degree++) {
    const everything = fit(xs, ys, training, degree);
    plane.path('fit on all points', curve(everything, plane), false, 'path');
    let total = 0.0;
    for (let r = 0; r < repeats; r++) {
      let foldTotal = 0.0;
      for (let f = 0; f < folds; f++) {
        const held = training.filter((k) => shuffles[r][k] === f);
        const kept = training.filter((k) => shuffles[r][k] !== f);
        const coefficients = fit(xs, ys, kept, degree);
        const error = squareError(coefficients, xs, ys, held);
        foldTotal += error;
        if (detailed) {
          plane.markAll(
            held.map((k) => dots[k]),
            'active',
          );
          plane.path('fit without the fold', curve(coefficients, plane), false, 'frontier');
          t.set('fold error', error);
          plane.markAll(
            held.map((k) => dots[k]),
            'idle',
          );
        }
      }
      chart.add(names[2 + r], degree, foldTotal / folds);
      total += foldTotal / folds;
    }
    validation.push(total / repeats);
    testErrors.push(squareError(everything, xs, ys, test));
    const trainingError = squareError(everything, xs, ys, training);
    table.setReal(degree, 0, trainingError);
    table.setReal(degree, 1, validation[degree]);
    table.setReal(degree, 2, testErrors[degree]);
    chart.add('training', degree, trainingError);
    chart.add('test', degree, testErrors[degree]);
  }

  let chosen = 0;
  let best = 0;
  for (let degree = 1; degree <= degrees; degree++) {
    if (validation[degree] < validation[chosen]) {
      chosen = degree;
    }
    if (testErrors[degree] < testErrors[best]) {
      best = degree;
    }
  }
  table.mark(chosen, 1, 'done');
  table.mark(best, 2, 'target');
  plane.path('fit on all points', curve(fit(xs, ys, training, chosen), plane), false, 'path');
  t.set('chosen degree', chosen);
  if (chosen === best) {
    t.note(`Cross-validation picks degree ${chosen}, which is also the degree with the lowest error on the ${test.length} held-back points`);
  } else {
    t.note(`Cross-validation picks degree ${chosen}; on the ${test.length} held-back points degree ${best} would have done best`);
  }
  if (folds === count) {
    t.note('Leave-one-out: every model is fitted to all points but one, so the estimate is nearly free of the pessimism of smaller training sets, and no shuffle can change it');
  } else if (repeats > 1) {
    t.note(`With ${folds} folds each model sees only ${count - Math.floor(count / folds)} of the ${count} points, and each shuffle of the same points gives a different validation curve`);
  }
}

/** Pearson's correlation over the listed rows. */
function correlation(xs: number[], ys: number[], members: number[]): number {
  let meanX = 0.0;
  let meanY = 0.0;
  for (const k of members) {
    meanX += xs[k];
    meanY += ys[k];
  }
  meanX /= members.length;
  meanY /= members.length;
  let cross = 0.0;
  let squareX = 0.0;
  let squareY = 0.0;
  for (const k of members) {
    cross += (xs[k] - meanX) * (ys[k] - meanY);
    squareX += (xs[k] - meanX) * (xs[k] - meanX);
    squareY += (ys[k] - meanY) * (ys[k] - meanY);
  }
  const spread = squareRoot(squareX * squareY);
  return spread > 0.0 ? cross / spread : 0.0;
}

/** Newton's method for the square root: the same steps in every language. */
function squareRoot(x: number): number {
  if (x <= 0.0) {
    return 0.0;
  }
  let guess = x > 1.0 ? x : 1.0;
  for (let i = 0; i < 80; i++) {
    const better = 0.5 * (guess + x / guess);
    if (better >= guess) {
      break;
    }
    guess = better;
  }
  return guess;
}

/** The `count` features most correlated with the target over these rows (by size; the first on a tie). Each
 * feature's correlation is written into the table and the chosen ones are marked. */
function strongest(columns: number[][], ys: number[], members: number[], count: number, table: TracedGrid, column: number): number[] {
  const scores: number[] = [];
  for (let j = 0; j < columns.length; j++) {
    const r = correlation(columns[j], ys, members);
    table.setReal(j, column, r);
    scores.push(r * r);
  }
  const chosen: number[] = [];
  for (let c = 0; c < count; c++) {
    let best = -1;
    for (let j = 0; j < columns.length; j++) {
      if (!chosen.includes(j) && (best < 0 || scores[j] > scores[best])) {
        best = j;
      }
    }
    chosen.push(best);
    table.mark(best, column, 'target');
  }
  chosen.sort((a, b) => a - b);
  return chosen;
}

/** Fit y = w0 + Σ w_j·feature_j on fitRows by least squares; the mean squared error on testRows. */
function regressionError(columns: number[][], ys: number[], chosen: number[], fitRows: number[], testRows: number[]): number {
  const rows = fitRows.map((k) => [1.0, ...chosen.map((j) => columns[j][k])]);
  const weights = leastSquares(
    rows,
    fitRows.map((k) => ys[k]),
  );
  let total = 0.0;
  for (const k of testRows) {
    let guess = weights[0];
    for (let c = 0; c < chosen.length; c++) {
      guess += weights[c + 1] * columns[chosen[c]][k];
    }
    total += (guess - ys[k]) * (guess - ys[k]);
  }
  return total / testRows.length;
}

/** Pure noise: no feature has anything to do with the target. Any skill an estimate reports is imagined. */
function leak(input: Input, t: Tracer): void {
  const prng = new Prng(input.seed);
  const count = input.points;
  const total = count + input.test;
  const width = input.features;
  const columns: number[][] = [];
  for (let j = 0; j < width; j++) {
    const column: number[] = [];
    for (let k = 0; k < total; k++) {
      column.push(prng.nextGaussian());
    }
    columns.push(column);
  }
  const ys: number[] = [];
  for (let k = 0; k < total; k++) {
    ys.push(prng.nextGaussian());
  }
  const training = range(0, count);
  const test = range(count, total);
  const folds = input.folds;
  const select = input.select;
  const fold = deal(prng, count, folds);
  t.legend('target', 'Selected feature');
  t.legend('rejected', 'Optimistic estimate');

  const table = t.table(
    'correlation with y',
    range(0, width).map((j) => `x${j + 1}`),
    ['all points', ...range(0, folds).map((f) => `without fold ${f + 1}`)],
  );
  const estimates = t.table('estimates', ['leaky CV', 'honest CV', 'new points', 'guess the mean'], ['mean squared error']);
  const chart = t.plot('error per fold', ['leaky', 'honest'], 'fold', 'mean squared error');
  t.note(`${width} features of pure noise and a target of pure noise: no model can beat guessing the mean on new points`);

  // Leaky: choose the features with every point, then cross-validate only the fitting.
  const leaked = strongest(columns, ys, training, select, table, 0);
  t.note(`Choose the ${select} features most correlated with y over all ${count} points, before any split`);
  let leakyTotal = 0.0;
  let honestTotal = 0.0;
  for (let f = 0; f < folds; f++) {
    const held = training.filter((k) => fold[k] === f);
    const kept = training.filter((k) => fold[k] !== f);
    const leaky = regressionError(columns, ys, leaked, kept, held);
    chart.add('leaky', f + 1, leaky);
    leakyTotal += leaky;
    // Honest: the choice of features is part of the model, so it is made again without the held-out fold.
    const own = strongest(columns, ys, kept, select, table, f + 1);
    const honest = regressionError(columns, ys, own, kept, held);
    chart.add('honest', f + 1, honest);
    honestTotal += honest;
  }
  estimates.setReal(0, 0, leakyTotal / folds);
  estimates.setReal(1, 0, honestTotal / folds);
  const fresh = regressionError(columns, ys, leaked, training, test);
  estimates.setReal(2, 0, fresh);
  let mean = 0.0;
  for (const k of training) {
    mean += ys[k];
  }
  mean /= count;
  let guess = 0.0;
  for (const k of test) {
    guess += (ys[k] - mean) * (ys[k] - mean);
  }
  estimates.setReal(3, 0, guess / test.length);
  if (leakyTotal < honestTotal) {
    estimates.mark(0, 0, 'rejected');
    t.note('The leaky estimate is lower than the honest one: the held-out folds helped choose the features, so they were never really held out');
  } else {
    t.note('Here the leaky estimate happens not to be lower: the leak is a bias on average, not a guarantee in every draw');
  }
}

export function run(input: Input, t: Tracer): void {
  if (input.mode === 'selection') {
    leak(input, t);
  } else {
    chooseDegree(input, t);
  }
}
