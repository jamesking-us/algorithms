// Ant colony optimisation: ants build tours by chance, favouring short roads and roads on good tours.
import { Prng, type PlaneSpec, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

/** The straight-line distance between every pair of cities. */
function roadLengths(xs: number[], ys: number[]): number[][] {
  const n = xs.length;
  const length: number[][] = [];
  for (let i = 0; i < n; i++) {
    length.push(new Array<number>(n).fill(0.0));
  }
  for (let i = 0; i < n; i++) {
    for (let j = 0; j < n; j++) {
      const dx = xs[i] - xs[j];
      const dy = ys[i] - ys[j];
      length[i][j] = Math.sqrt(dx * dx + dy * dy);
    }
  }
  return length;
}

/** The base multiplied by itself `exponent` times. The exponents here are small whole numbers. */
function power(base: number, exponent: number): number {
  let result = 1.0;
  for (let i = 0; i < exponent; i++) {
    result *= base;
  }
  return result;
}

/** The length of a round trip through the cities in the order given. */
function tourLength(length: number[][], tour: number[]): number {
  let total = 0.0;
  for (let k = 0; k < tour.length; k++) {
    total += length[tour[k]][tour[(k + 1) % tour.length]];
  }
  return total;
}

/** The positions of a tour's cities, in the order it visits them. */
function route(xs: number[], ys: number[], tour: number[]): [number, number][] {
  return tour.map((city) => [xs[city], ys[city]]);
}

/** One ant's tour: from a random city, keep choosing the next city by chance, weighted by appeal. */
function buildTour(
  plane: TracedPlane, cities: number[], length: number[][], pheromone: number[][],
  alpha: number, beta: number, prng: Prng,
): number[] {
  const n = cities.length;
  let current = prng.nextInt(n);
  const visited = new Array<boolean>(n).fill(false);
  visited[current] = true;
  const tour = [current];
  plane.mark(cities[current], 'active');
  plane.path('ant tour', [[plane.x(cities[current]), plane.y(cities[current])]], false, 'frontier');

  while (tour.length < n) {
    // The appeal of a road is the strength of its trail to the power alpha
    // times its nearness (one over its length) to the power beta.
    const appeal = new Array<number>(n).fill(0.0);
    let total = 0.0;
    for (let city = 0; city < n; city++) {
      if (!visited[city]) {
        const trail = power(pheromone[current][city], alpha);
        const nearness = power(1.0 / length[current][city], beta);
        appeal[city] = trail * nearness;
        total += appeal[city];
      }
    }

    // Spin a wheel on which every city still to visit has a slice as wide as its appeal.
    let spin = prng.nextDouble() * total;
    let chosen = -1;
    for (let city = 0; city < n; city++) {
      if (!visited[city]) {
        chosen = city;
        spin -= appeal[city];
        if (spin < 0.0) {
          break;
        }
      }
    }

    visited[chosen] = true;
    tour.push(chosen);
    current = chosen;
    plane.mark(cities[current], 'active');
    plane.extend('ant tour', plane.x(cities[current]), plane.y(cities[current]));
  }

  plane.markAll(cities, 'idle');
  return tour;
}

/** For the picture only: the strongest trail that passes near a position, fading away from its road. */
function trailNear(xs: number[], ys: number[], pheromone: number[][], x: number, y: number): number {
  const reach = 0.045; // how far from a road its trail is still drawn
  let strongest = 0.0;
  const n = xs.length;
  for (let i = 0; i < n; i++) {
    for (let j = i + 1; j < n; j++) {
      // How far along the road from i to j is the place on it nearest to (x, y)?
      const roadX = xs[j] - xs[i];
      const roadY = ys[j] - ys[i];
      let along = ((x - xs[i]) * roadX + (y - ys[i]) * roadY) / (roadX * roadX + roadY * roadY);
      if (along < 0.0) {
        along = 0.0;
      }
      if (along > 1.0) {
        along = 1.0;
      }
      const dx = x - (xs[i] + along * roadX);
      const dy = y - (ys[i] + along * roadY);
      const shown = pheromone[i][j] * (1.0 - (dx * dx + dy * dy) / (reach * reach));
      if (shown > strongest) {
        strongest = shown;
      }
    }
  }
  return Math.floor(strongest * 100.0) / 100.0; // hundredths are plenty for a picture
}

/** Return the shortest tour any ant found, and its length. The cities must all be in different places. */
export function antColony(
  plane: TracedPlane, chart: TracedPlot, t: Tracer, cities: number[], ants: number, iterations: number,
  alpha: number, beta: number, evaporation: number, deposit: number, prng: Prng,
): [number[], number] {
  const n = cities.length;
  const xs = cities.map((city) => plane.x(city));
  const ys = cities.map((city) => plane.y(city));
  const length = roadLengths(xs, ys);
  const pheromone: number[][] = []; // every road starts with the same trail
  for (let i = 0; i < n; i++) {
    pheromone.push(new Array<number>(n).fill(1.0));
  }
  plane.setField(49, 49, (x, y) => trailNear(xs, ys, pheromone, x, y));
  let bestTour: number[] = [];
  let bestLength = 0.0;

  for (let iteration = 1; iteration <= iterations; iteration++) {
    t.set('iteration', iteration);
    const tours: number[][] = [];
    const lengths: number[] = [];
    let total = 0.0;
    for (let ant = 0; ant < ants; ant++) {
      if (iteration > 1) {
        t.pause(); // after the first iteration only the finished tour is shown
      }
      const tour = buildTour(plane, cities, length, pheromone, alpha, beta, prng);
      t.resume();
      const travelled = tourLength(length, tour);
      plane.path('ant tour', route(xs, ys, tour), true, 'frontier');
      t.set('tour length', travelled);
      if (bestTour.length === 0 || travelled < bestLength) {
        bestTour = tour;
        bestLength = travelled;
        plane.path('best tour', route(xs, ys, tour), true, 'path');
        t.set('best length', bestLength);
      }
      tours.push(tour);
      lengths.push(travelled);
      total += travelled;
    }

    // Every trail fades a little, then each ant strengthens the roads of its own tour:
    // the shorter the tour, the more it lays down.
    const kept = 1.0 - evaporation;
    for (let i = 0; i < n; i++) {
      for (let j = 0; j < n; j++) {
        pheromone[i][j] *= kept;
      }
    }
    tours.forEach((tour, m) => {
      const travelled = lengths[m];
      for (let k = 0; k < n; k++) {
        const a = tour[k];
        const b = tour[(k + 1) % n];
        pheromone[a][b] += deposit / travelled;
        pheromone[b][a] = pheromone[a][b];
      }
    });
    plane.setField(49, 49, (x, y) => trailNear(xs, ys, pheromone, x, y));
    chart.add('best', iteration, bestLength);
    chart.add('mean', iteration, total / ants);
    if (iteration === 1 && iterations > 1) {
      t.note('That iteration showed every choice. From here on each ant\'s finished tour is drawn in one step');
    }
  }

  plane.path('ant tour', []);
  return [bestTour, bestLength];
}

interface Input {
  plane: PlaneSpec;
  cities: { x: number; y: number; label: string }[];
  ants: number;
  iterations: number;
  alpha: number;
  beta: number;
  evaporation: number;
  deposit: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('map', input.plane);
  const cities = input.cities.map((city) => plane.add(city.x, city.y, city.label));
  const chart = t.plot('length', ['best', 'mean'], 'iteration', 'tour length');
  antColony(
    plane, chart, t, cities, input.ants, input.iterations, input.alpha, input.beta,
    input.evaporation, input.deposit, new Prng(input.seed),
  );
}
