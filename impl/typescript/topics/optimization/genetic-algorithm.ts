// A genetic algorithm: breed a population of candidate answers towards the top of a landscape.
import { Prng, fmath, type PlaneSpec, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

/** A hill: centre x, centre y, height and width. */
type Hill = [number, number, number, number];

/** The landscape: a sum of smooth hills. This is the fitness the algorithm tries to raise. */
function height(hills: Hill[], x: number, y: number): number {
  let total = 0.0;
  for (const [cx, cy, tall, wide] of hills) {
    const dx = x - cx;
    const dy = y - cy;
    total += tall * fmath.exp(-(dx * dx + dy * dy) / (2.0 * wide * wide));
  }
  return total;
}

/** The index of the largest fitness; the earliest one if several are equal. */
function fittest(fitness: number[]): number {
  let best = 0;
  for (let i = 1; i < fitness.length; i++) {
    if (fitness[i] > fitness[best]) {
      best = i;
    }
  }
  return best;
}

/** Selection: pick two individuals at random and return the fitter one. */
function tournament(plane: TracedPlane, prng: Prng, population: number[], fitness: number[]): number {
  const a = prng.nextInt(population.length);
  const b = prng.nextInt(population.length);
  plane.pair(population[a], population[b]);
  const winner = fitness[a] >= fitness[b] ? a : b;
  plane.mark(population[winner], 'active');
  return winner;
}

/** Mutation: now and then, nudge a gene by a random amount. The result stays within bounds. */
function mutate(prng: Prng, gene: number, rate: number, spread: number, low: number, high: number): number {
  if (prng.nextDouble() < rate) {
    gene += prng.nextGaussian() * spread;
  }
  return Math.min(Math.max(gene, low), high);
}

/** Add this generation's best and mean fitness to the chart. */
function record(chart: TracedPlot, t: Tracer, generation: number, fitness: number[]): void {
  let total = 0.0;
  for (const value of fitness) {
    total += value;
  }
  const best = fitness[fittest(fitness)];
  chart.add('best', generation, best);
  chart.add('mean', generation, total / fitness.length);
  t.set('best fitness', best);
}

/** Return the best position found. An individual's two genes are its x and y. */
export function geneticAlgorithm(
  plane: TracedPlane, chart: TracedPlot, t: Tracer, hills: Hill[],
  size: number, generations: number, rate: number, spread: number, prng: Prng,
): [number, number] {
  let population: number[] = [];
  let fitness: number[] = [];
  for (let i = 0; i < size; i++) {
    const x = plane.xMin() + prng.nextDouble() * (plane.xMax() - plane.xMin());
    const y = plane.yMin() + prng.nextDouble() * (plane.yMax() - plane.yMin());
    const individual = plane.add(x, y);
    plane.probe(individual);
    population.push(individual);
    fitness.push(height(hills, x, y));
  }
  record(chart, t, 0, fitness);

  for (let generation = 1; generation <= generations; generation++) {
    t.set('generation', generation);
    // Elitism: the best individual passes to the next generation unchanged.
    const elite = fittest(fitness);
    const eliteChild = plane.add(plane.x(population[elite]), plane.y(population[elite]));
    plane.mark(eliteChild, 'frontier');
    const children = [eliteChild];
    const childFitness = [fitness[elite]];

    while (children.length < size) {
      const first = tournament(plane, prng, population, fitness);
      const second = tournament(plane, prng, population, fitness);
      // Crossover: each gene comes from one parent or the other.
      const xParent = prng.nextInt(2) === 0 ? first : second;
      const yParent = prng.nextInt(2) === 0 ? first : second;
      const x = plane.x(population[xParent]);
      const y = plane.y(population[yParent]);
      const child = plane.add(x, y);
      plane.mark(child, 'frontier');
      const mutatedX = mutate(prng, x, rate, spread, plane.xMin(), plane.xMax());
      const mutatedY = mutate(prng, y, rate, spread, plane.yMin(), plane.yMax());
      if (mutatedX !== x || mutatedY !== y) {
        plane.move(child, mutatedX, mutatedY);
      }
      plane.probe(child);
      children.push(child);
      childFitness.push(height(hills, mutatedX, mutatedY));
      plane.mark(population[first], 'idle');
      plane.mark(population[second], 'idle');
    }

    // The children replace their parents.
    plane.removeAll(population);
    plane.markAll(children, 'idle');
    population = children;
    fitness = childFitness;
    record(chart, t, generation, fitness);
  }

  const best = fittest(fitness);
  plane.mark(population[best], 'path');
  return [plane.x(population[best]), plane.y(population[best])];
}

interface Input {
  hills: Hill[];
  plane: PlaneSpec;
  population: number;
  generations: number;
  mutation_rate: number;
  mutation_spread: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  const hills = input.hills;
  const plane = t.plane('landscape', input.plane);
  plane.setField(33, 33, (x, y) => height(hills, x, y), true);
  const chart = t.plot('fitness', ['best', 'mean'], 'generation', 'fitness');
  geneticAlgorithm(
    plane, chart, t, hills, input.population, input.generations,
    input.mutation_rate, input.mutation_spread, new Prng(input.seed),
  );
}
