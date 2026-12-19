// Shapley values: sharing out one prediction among the features that produced it.
//
// The features are added to a baseline one at a time, in some order, and each is credited with the amount the
// model's output moves when it joins. That amount depends on the order, so it is averaged over every ordering
// (or, as an estimate, over a few orderings drawn at random). A feature that has not joined yet is "absent":
// the model is given its baseline value instead of its real one.
import { Prng, type TracedGrid, type TracedPlot, type Tracer } from '#algoviz';

const SAME = 1e-9; // two contributions closer than this are treated as equal

interface ModelSpec {
  bias: number;
  terms: { weight: number; of: number[] }[];
}

/** A sum of products: output = bias + Σ weight·(the product of the inputs the term names). */
class Model {
  readonly bias: number;
  readonly weights: number[];
  readonly members: number[][];

  constructor(spec: ModelSpec) {
    this.bias = spec.bias;
    this.weights = spec.terms.map((term) => term.weight);
    this.members = spec.terms.map((term) => [...term.of]);
  }

  output(x: number[]): number {
    let total = this.bias;
    for (let k = 0; k < this.weights.length; k++) {
      let product = this.weights[k];
      for (const i of this.members[k]) {
        product *= x[i];
      }
      total += product;
    }
    return total;
  }
}

/** The model's output with the coalition's features at their real values and the rest at the baseline.
 *
 * A coalition is a set of features, held as a bit mask: bit i is set when feature i has joined. */
function coalitionOutput(model: Model, point: number[], baseline: number[], coalition: number): number {
  const mixed: number[] = [];
  for (let i = 0; i < point.length; i++) {
    mixed.push(((coalition >> i) & 1) === 1 ? point[i] : baseline[i]);
  }
  return model.output(mixed);
}

function coalitionName(names: string[], coalition: number): string {
  const present = names.filter((_, i) => ((coalition >> i) & 1) === 1);
  return present.length > 0 ? present.join('+') : 'none';
}

function orderingName(names: string[], order: number[]): string {
  return order.map((i) => names[i]).join(', ');
}

/** Rearranges `order` into the next ordering in dictionary order; false if it was the last one. */
function nextOrdering(order: number[]): boolean {
  let i = order.length - 2;
  while (i >= 0 && order[i] > order[i + 1]) {
    i -= 1;
  }
  if (i < 0) {
    return false;
  }
  let j = order.length - 1;
  while (order[j] < order[i]) {
    j -= 1;
  }
  [order[i], order[j]] = [order[j], order[i]];
  let lo = i + 1;
  let hi = order.length - 1;
  while (lo < hi) {
    [order[lo], order[hi]] = [order[hi], order[lo]];
    lo += 1;
    hi -= 1;
  }
  return true;
}

/** What each feature adds when the features join in this order, indexed by feature. */
function contributions(outputs: number[], order: number[]): number[] {
  const gains = new Array<number>(order.length).fill(0.0);
  let coalition = 0;
  for (const feature of order) {
    const joined = coalition | (1 << feature);
    gains[feature] = outputs[joined] - outputs[coalition];
    coalition = joined;
  }
  return gains;
}

/** The Shapley values: each feature's contribution averaged over every ordering. */
function exactValues(outputs: number[], count: number): number[] {
  const totals = new Array<number>(count).fill(0.0);
  const order = identity(count);
  let orderings = 0;
  while (true) {
    const gains = contributions(outputs, order);
    for (let i = 0; i < count; i++) {
      totals[i] += gains[i];
    }
    orderings += 1;
    if (!nextOrdering(order)) {
      break;
    }
  }
  return totals.map((total) => total / orderings);
}

/** Whether a and b always add the same amount to any coalition that holds neither of them. */
function interchangeable(outputs: number[], count: number, a: number, b: number): boolean {
  for (let coalition = 0; coalition < 1 << count; coalition++) {
    if (((coalition >> a) & 1) === 1 || ((coalition >> b) & 1) === 1) {
      continue;
    }
    if (Math.abs(outputs[coalition | (1 << a)] - outputs[coalition | (1 << b)]) > SAME) {
      return false;
    }
  }
  return true;
}

/** 0, 1, ..., count - 1. */
function identity(count: number): number[] {
  const order: number[] = [];
  for (let i = 0; i < count; i++) {
    order.push(i);
  }
  return order;
}

/** The traced part: orderings are walked one at a time and the running averages kept. */
class Walk {
  private readonly t: Tracer;
  private readonly names: string[];
  private readonly outputs: number[];
  private readonly coalitions: TracedGrid;
  private readonly orderings: TracedGrid;
  private readonly chart: TracedPlot;
  private readonly totals: number[];
  seen = 0;
  orderMatters = false;
  private first: number[] = [];

  constructor(t: Tracer, names: string[], outputs: number[], coalitions: TracedGrid) {
    this.t = t;
    this.names = names;
    this.outputs = outputs;
    this.coalitions = coalitions;
    this.orderings = t.table('orderings', [], names);
    this.chart = t.plot('running average', names, 'orderings so far', 'average contribution');
    this.totals = new Array<number>(names.length).fill(0.0);
  }

  /** Adds the features in this order, crediting each with the change in output as it joins. */
  take(order: number[]): void {
    const row = this.orderings.addRow(orderingName(this.names, order));
    const gains = contributions(this.outputs, order);
    let coalition = 0;
    for (const feature of order) {
      coalition |= 1 << feature;
      this.coalitions.mark(coalition, 0, 'active');
      this.orderings.setReal(row, feature, gains[feature]);
    }
    coalition = 0;
    for (const feature of order) {
      coalition |= 1 << feature;
      this.coalitions.mark(coalition, 0, 'idle');
    }
    if (this.seen === 0) {
      this.first = gains;
    }
    this.seen += 1;
    for (let i = 0; i < this.names.length; i++) {
      if (Math.abs(gains[i] - this.first[i]) > SAME) {
        this.orderMatters = true;
      }
      this.totals[i] += gains[i];
      this.chart.add(this.names[i], this.seen, this.totals[i] / this.seen);
    }
    this.t.set('orderings', this.seen);
  }

  averages(): number[] {
    return this.totals.map((total) => total / this.seen);
  }
}

interface Input {
  features: string[];
  point: number[];
  baseline: number[];
  model: ModelSpec;
  samples: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  const names = input.features;
  const count = names.length;
  const point = input.point;
  const baseline = input.baseline;
  const model = new Model(input.model);
  const samples = input.samples;
  t.legend('active', 'Coalitions this ordering passes through');
  t.legend('done', 'Interchangeable features');
  t.legend('target', 'Furthest from the exact value');

  const columns = samples > 0 ? ['value here', 'baseline', 'estimate', 'exact'] : ['value here', 'baseline', 'Shapley value'];
  const features = t.table('features', names, columns);
  for (let i = 0; i < count; i++) {
    features.setReal(i, 0, point[i]);
    features.setReal(i, 1, baseline[i]);
  }

  // The model is run once for every coalition: members at their real values, the rest at the baseline.
  const coalitionNames: string[] = [];
  for (let c = 0; c < 1 << count; c++) {
    coalitionNames.push(coalitionName(names, c));
  }
  const coalitions = t.table('coalitions', coalitionNames, ['model output']);
  const outputs: number[] = [];
  for (let coalition = 0; coalition < 1 << count; coalition++) {
    outputs.push(coalitionOutput(model, point, baseline, coalition));
    coalitions.setReal(coalition, 0, outputs[coalition]);
  }
  const everyone = (1 << count) - 1;
  const gap = outputs[everyone] - outputs[0];
  t.set('baseline output', outputs[0]);
  t.set('prediction', outputs[everyone]);
  t.set('prediction - baseline output', gap);
  t.note('Each ordering adds the features to the baseline one at a time; a feature is credited with the change in output when it joins');

  const walk = new Walk(t, names, outputs, coalitions);
  if (samples > 0) {
    const prng = new Prng(input.seed);
    for (let s = 0; s < samples; s++) {
      const order = identity(count);
      prng.shuffle(order);
      walk.take(order);
    }
  } else {
    const order = identity(count);
    while (true) {
      walk.take(order);
      if (!nextOrdering(order)) {
        break;
      }
    }
  }

  const values = walk.averages();
  let total = 0.0;
  for (let i = 0; i < count; i++) {
    features.setReal(i, 2, values[i]);
    total += values[i];
  }
  t.set('sum of values', total);

  if (samples > 0) {
    const exact = exactValues(outputs, count);
    let worst = 0;
    for (let i = 0; i < count; i++) {
      features.setReal(i, 3, exact[i]);
      if (Math.abs(values[i] - exact[i]) > Math.abs(values[worst] - exact[worst])) {
        worst = i;
      }
    }
    const error = Math.abs(values[worst] - exact[worst]);
    t.set('largest error', error);
    if (error > SAME) {
      features.mark(worst, 2, 'target');
      t.note(`${samples} sampled orderings still add up to the gap exactly, because every single ordering does; the split between features is what is off, most for ${names[worst]}`);
    } else {
      t.note(`${samples} sampled orderings happen to give the exact values here`);
    }
    return;
  }

  let twins = false;
  for (let a = 0; a < count; a++) {
    for (let b = a + 1; b < count; b++) {
      if (interchangeable(outputs, count, a, b) && Math.abs(values[a]) > SAME) {
        features.mark(a, 2, 'done');
        features.mark(b, 2, 'done');
        twins = true;
        t.note(`${names[a]} and ${names[b]} add the same amount to every coalition that has neither, so they get equal credit`);
      }
    }
  }
  if (!walk.orderMatters) {
    t.note('Every ordering gives each feature the same contribution: with no interactions in the model, order does not matter');
  } else if (!twins) {
    t.note(`What a feature adds depends on who joined before it; its Shapley value is the average over all ${walk.seen} orderings`);
  }
  if (Math.abs(total - gap) <= SAME) {
    t.note('The values add up to the prediction minus the baseline output: nothing is left over and nothing is counted twice');
  }
}
