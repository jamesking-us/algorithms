// Integrated gradients: credit each input feature with its share of the change in a model's output.
//
// The plain gradient says how the output moves for a tiny change at the input itself, and says nothing when the
// model is saturated there. Integrated gradients walks a straight line from a baseline input to the real one, takes
// the gradient at m points along it, and credits feature i with (x_i - baseline_i) times the average gradient: a
// Riemann sum for the integral of the gradient along the path. The credits add up to f(x) - f(baseline).
import { fmath, type TracedPlot, type Tracer } from '#algoviz';

interface ModelSpec {
  bias: number;
  terms: { weight: number; of: number[] }[];
  link: string;
}

/** f(x) = link(bias + Σ weight·(the product of the inputs the term names)), with the identity or the sigmoid
 * as the link. Small enough that its gradient can be written out by hand. */
class Model {
  readonly bias: number;
  readonly weights: number[];
  readonly members: number[][];
  readonly sigmoid: boolean;

  constructor(spec: ModelSpec) {
    this.bias = spec.bias;
    this.weights = spec.terms.map((term) => term.weight);
    this.members = spec.terms.map((term) => [...term.of]);
    this.sigmoid = spec.link === 'sigmoid';
  }

  inner(x: number[]): number {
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

  output(x: number[]): number {
    const z = this.inner(x);
    return this.sigmoid ? fmath.sigmoid(z) : z;
  }

  /** ∂f/∂x_i for every feature: the chain rule through the link, then each term's other factors. */
  gradient(x: number[]): number[] {
    const slopes = new Array<number>(x.length).fill(0.0);
    for (let k = 0; k < this.weights.length; k++) {
      for (const i of this.members[k]) {
        let product = this.weights[k];
        for (const other of this.members[k]) {
          if (other !== i) {
            product *= x[other];
          }
        }
        slopes[i] += product;
      }
    }
    if (this.sigmoid) {
      const s = fmath.sigmoid(this.inner(x));
      for (let i = 0; i < x.length; i++) {
        slopes[i] *= s * (1.0 - s);
      }
    }
    return slopes;
  }
}

/** A non-negative number as text with three decimals, the same in every language. */
function threePlaces(x: number): string {
  const thousandths = Math.trunc(x * 1000.0 + 0.5);
  return `${Math.floor(thousandths / 1000)}.${Math.floor(thousandths / 100) % 10}${Math.floor(thousandths / 10) % 10}${thousandths % 10}`;
}

function factorial(n: number): number {
  let result = 1;
  for (let k = 2; k <= n; k++) {
    result *= k;
  }
  return result;
}

/** Exact Shapley values against the same baseline, by the weighted sum over coalitions, for comparison. */
function shapley(model: Model, point: number[], baseline: number[]): number[] {
  const n = point.length;
  const outputs: number[] = [];
  for (let coalition = 0; coalition < 1 << n; coalition++) {
    const mixed = point.map((value, i) => (((coalition >> i) & 1) === 1 ? value : baseline[i]));
    outputs.push(model.output(mixed));
  }
  const values = new Array<number>(n).fill(0.0);
  for (let i = 0; i < n; i++) {
    for (let coalition = 0; coalition < 1 << n; coalition++) {
      if (((coalition >> i) & 1) === 1) {
        continue;
      }
      let size = 0;
      for (let j = 0; j < n; j++) {
        size += (coalition >> j) & 1;
      }
      const share = (factorial(size) * factorial(n - size - 1)) / factorial(n);
      values[i] += share * (outputs[coalition | (1 << i)] - outputs[coalition]);
    }
  }
  return values;
}

/** The midpoint rule: the gradient at the middle of each of m equal pieces of the path, alpha = 0.5/m, 1.5/m, ...,
 * (m - 0.5)/m of the way from the baseline to the input. */
function integratedGradients(
  model: Model,
  point: number[],
  baseline: number[],
  steps: number,
  names: string[],
  path: TracedPlot,
  pathSeries: string,
  soFar: TracedPlot,
): number[] {
  const n = point.length;
  const sums = new Array<number>(n).fill(0.0);
  for (let k = 1; k <= steps; k++) {
    const alpha = (k - 0.5) / steps;
    const between = point.map((value, i) => baseline[i] + alpha * (value - baseline[i]));
    const slopes = model.gradient(between);
    path.add(pathSeries, alpha, model.output(between));
    for (let i = 0; i < n; i++) {
      sums[i] += slopes[i];
      soFar.add(names[i], alpha, ((point[i] - baseline[i]) * sums[i]) / steps);
    }
  }
  return point.map((value, i) => ((value - baseline[i]) * sums[i]) / steps);
}

interface Input {
  features: string[];
  model: ModelSpec;
  point: number[];
  baselines: { name: string; values: number[] }[];
  steps: number;
}

export function run(input: Input, t: Tracer): void {
  const names = input.features;
  const n = names.length;
  const model = new Model(input.model);
  const point = input.point;
  const baselines = input.baselines;
  const steps = input.steps;
  t.legend('target', 'Gradient near zero, feature still matters');

  const columns = ['input', 'gradient', 'grad x input'];
  for (const b of baselines) {
    columns.push(`baseline ${b.name}`, `IG from ${b.name}`, `Shapley from ${b.name}`);
  }
  const table = t.table('features', names, columns);
  const slopes = model.gradient(point);
  let plain = 0.0;
  for (let i = 0; i < n; i++) {
    table.setReal(i, 0, point[i]);
    table.setReal(i, 1, slopes[i]);
    table.setReal(i, 2, slopes[i] * point[i]);
    plain += slopes[i] * point[i];
  }
  t.set('sum of grad x input', plain);
  const prediction = model.output(point);
  t.set('f(input)', prediction);

  const path = t.plot(
    'along the path',
    baselines.map((b) => `from ${b.name}`),
    'alpha',
    'model output',
  );
  path.reference('f(input)', prediction);
  t.note(`Gradient times input uses the slope at the input alone. Integrated gradients averages the slope at ${steps} points on the straight path from a baseline`);

  for (let c = 0; c < baselines.length; c++) {
    const baseline = baselines[c].values;
    const name = baselines[c].name;
    const column = 3 + 3 * c;
    for (let i = 0; i < n; i++) {
      table.setReal(i, column, baseline[i]);
    }
    const start = model.output(baseline);
    path.reference(`f(${name})`, start);
    const soFar = t.plot(`attribution from ${name}`, names, 'alpha', 'attribution so far');
    const credits = integratedGradients(model, point, baseline, steps, names, path, `from ${name}`, soFar);
    const values = shapley(model, point, baseline);
    let total = 0.0;
    for (let i = 0; i < n; i++) {
      table.setReal(i, column + 1, credits[i]);
      table.setReal(i, column + 2, values[i]);
      total += credits[i];
    }
    const gap = prediction - start;
    t.set(`f(input) - f(${name})`, gap);
    t.set(`sum of IG from ${name}`, total);
    const error = total >= gap ? total - gap : gap - total;
    if (error <= 0.01 * (gap >= 0.0 ? gap : -gap) + 1e-9) {
      t.note(`From ${name}: the attributions add up to f(input) - f(${name}), as completeness promises`);
    } else {
      t.note(`From ${name}: the attributions miss f(input) - f(${name}) by ${threePlaces(error)}: ${steps} steps are too few for this path`);
    }
    let flat = 0;
    for (let i = 0; i < n; i++) {
      const change = slopes[i] * point[i];
      if ((change >= 0.0 ? change : -change) < 0.01 && (credits[i] >= 0.0 ? credits[i] : -credits[i]) >= 0.05) {
        table.mark(i, 2, 'target');
        table.mark(i, column + 1, 'target');
        flat += 1;
      }
    }
    const miss = plain >= gap ? plain - gap : gap - plain;
    if (c === 0 && flat === 0 && miss > 0.01 * (gap >= 0.0 ? gap : -gap) + 1e-9) {
      t.note(`Gradient times input adds up to something else than f(input) - f(${name}): it carries no such guarantee`);
    }
    if (flat > 0) {
      t.note(`The model is saturated at the input: the gradient is almost flat there, so gradient times input gives ${flat} of the ${n} features almost no credit, though the path shows the output climbing as they move`);
    }
  }
}
