// Matrix factorization: learn a few numbers per user and per item whose products reproduce the known ratings, then use them to fill the gaps.
//
// Each user u gets a vector p_u and each item i a vector q_i, both of length k. The predicted rating is the dot
// product p_u . q_i. Stochastic gradient descent visits the known ratings one at a time, in a random order
// each epoch, and nudges both vectors to shrink the error e = r - p_u . q_i, with a small penalty on their size
// so that they do not grow to fit noise:
//
//     p_u += rate * (e * q_i - penalty * p_u)        q_i += rate * (e * p_u - penalty * q_i)
//
// The gaps are never trained on. Their predictions come for free, from vectors shaped by the other ratings.
import { Prng, type TracedGrid, type TracedPlot, type Tracer } from '#algoviz';

/** p_u . q_i, untraced. */
function predict(users: TracedGrid, items: TracedGrid, u: number, i: number): number {
  let total = 0.0;
  for (let f = 0; f < users.cols(); f++) {
    total += users.realValue(u, f) * items.realValue(i, f);
  }
  return total;
}

/** One update from one known rating; returns the error before it. */
function sgdStep(users: TracedGrid, items: TracedGrid, u: number, i: number, rating: number, rate: number, penalty: number): number {
  const error = rating - predict(users, items, u, i);
  for (let f = 0; f < users.cols(); f++) {
    const p = users.realValue(u, f);
    const q = items.realValue(i, f);
    users.setReal(u, f, p + rate * (error * q - penalty * p));
    items.setReal(i, f, q + rate * (error * p - penalty * q));
  }
  return error;
}

function meanSquaredError(users: TracedGrid, items: TracedGrid, known: [number, number, number][]): number {
  let total = 0.0;
  for (const [u, i, rating] of known) {
    const e = rating - predict(users, items, u, i);
    total += e * e;
  }
  return total / known.length;
}

/** Write the prediction into every cell that had no rating. */
function fillGaps(ratings: TracedGrid, users: TracedGrid, items: TracedGrid, gaps: [number, number][]): void {
  for (const [u, i] of gaps) {
    ratings.setReal(u, i, predict(users, items, u, i));
  }
}

/** Train on the known ratings for a number of epochs.
 *
 * The first epoch is shown in full; after that the error is plotted every epoch, and the tables are brought
 * up to date every `every` epochs and at the end. */
function factorize(
  ratings: TracedGrid,
  users: TracedGrid,
  items: TracedGrid,
  chart: TracedPlot,
  t: Tracer,
  prng: Prng,
  epochs: number,
  every: number,
  rate: number,
  penalty: number,
): number {
  const known: [number, number, number][] = [];
  const gaps: [number, number][] = [];
  for (let u = 0; u < ratings.rows(); u++) {
    for (let i = 0; i < ratings.cols(); i++) {
      if (ratings.value(u, i) !== 0) {
        known.push([u, i, ratings.realValue(u, i)]);
      } else {
        gaps.push([u, i]);
      }
    }
  }
  for (const [u, i] of gaps) {
    ratings.mark(u, i, 'frontier');
  }
  chart.add('mean squared error', 0, meanSquaredError(users, items, known));
  const order: number[] = [];
  for (let k = 0; k < known.length; k++) {
    order.push(k);
  }
  for (let epoch = 1; epoch <= epochs; epoch++) {
    if (epoch > 1) {
      t.pause();
    }
    prng.shuffle(order);
    for (const k of order) {
      const [u, i] = known[k];
      const rating = ratings.getReal(u, i);
      sgdStep(users, items, u, i, rating, rate, penalty);
    }
    t.resume();
    const error = meanSquaredError(users, items, known);
    chart.add('mean squared error', epoch, error);
    if (epoch > 1 && epoch % every !== 0 && epoch !== epochs) {
      continue;
    }
    if (epoch > 1) {
      for (let u = 0; u < users.rows(); u++) {
        // the tables were not shown changing while recording was paused
        for (let f = 0; f < users.cols(); f++) {
          users.setReal(u, f, users.realValue(u, f));
        }
      }
      for (let i = 0; i < items.rows(); i++) {
        for (let f = 0; f < items.cols(); f++) {
          items.setReal(i, f, items.realValue(i, f));
        }
      }
    }
    t.set('epoch', epoch);
    t.set('mean squared error', error);
    fillGaps(ratings, users, items, gaps);
    if (epoch === 1 && epochs > 1) {
      t.note(`Skipping ahead: the tables are shown again every ${every} epochs`);
    }
  }
  return meanSquaredError(users, items, known);
}

interface Input {
  users: string[];
  items: string[];
  factors: number;
  ratings: (number | null)[][];
  seed: number;
  epochs: number;
  every: number;
  rate: number;
  penalty: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('frontier', 'Predicted');
  const names = input.users;
  const titles = input.items;
  const k = input.factors;
  const ratings = t.grid('ratings', { values: input.ratings, row_labels: names, col_labels: titles });
  const factorLabels: string[] = [];
  for (let f = 0; f < k; f++) {
    factorLabels.push(`f${f + 1}`);
  }
  const prng = new Prng(input.seed);
  // Small random starting vectors, users first, then items.
  const start: number[][] = [];
  for (let r = 0; r < names.length + titles.length; r++) {
    const row: number[] = [];
    for (let f = 0; f < k; f++) {
      row.push(0.1 + 0.4 * prng.nextDouble());
    }
    start.push(row);
  }
  const users = t.grid('users', { values: start.slice(0, names.length), row_labels: names, col_labels: factorLabels });
  const items = t.grid('items', { values: start.slice(names.length), row_labels: titles, col_labels: factorLabels });
  const chart = t.plot('training', ['mean squared error'], 'epoch', 'mean squared error');
  factorize(ratings, users, items, chart, t, prng, input.epochs, input.every, input.rate, input.penalty);
}
