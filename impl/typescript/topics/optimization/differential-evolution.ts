// Differential evolution (DE/rand/1/bin): move a population downhill by the differences between members.
import { Prng, fmath, type PlaneSpec, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

// A surface is [cx, cy, a, b, ripple, frequency]. With dx and dy measured from (cx, cy),
// f = a·dx² + b·dy² + ripple·(2 − cos(frequency·dx) − cos(frequency·dy)).
// It is a bowl with its lowest point, 0, at (cx, cy); a positive ripple adds a grid of dips to it.
type Surface = number[];

/** The function to minimise. Lower is better. */
function value(surface: Surface, x: number, y: number): number {
  const [cx, cy, a, b, ripple, frequency] = surface;
  const dx = x - cx;
  const dy = y - cy;
  const bowl = a * dx * dx + b * dy * dy;
  const dips = 2.0 - fmath.cos(frequency * dx) - fmath.cos(frequency * dy);
  return bowl + ripple * dips;
}

/** Three different members of the population, none of them the target. */
function pickDonors(prng: Prng, size: number, target: number): [number, number, number] {
  const donors: number[] = [];
  while (donors.length < 3) {
    const candidate = prng.nextInt(size);
    if (candidate !== target && !donors.includes(candidate)) {
      donors.push(candidate);
    }
  }
  return [donors[0], donors[1], donors[2]];
}

/** The index of the smallest value; the earliest one if several are equal. */
function lowest(values: number[]): number {
  let best = 0;
  for (let i = 1; i < values.length; i++) {
    if (values[i] < values[best]) {
      best = i;
    }
  }
  return best;
}

/** Add this generation's best and mean value to the chart. */
function record(chart: TracedPlot, t: Tracer, generation: number, values: number[]): void {
  let total = 0.0;
  for (const v of values) {
    total += v;
  }
  const best = values[lowest(values)];
  chart.add('best', generation, best);
  chart.add('mean', generation, total / values.length);
  t.set('best value', best);
}

/**
 * Return the best position found. The population needs at least four members.
 *
 * A member that is replaced moves at once, so later trials in the same generation already use it.
 * The first `detailed` generations are traced step by step; after that only the moves are.
 */
export function differentialEvolution(
  plane: TracedPlane, chart: TracedPlot, t: Tracer, surface: Surface,
  size: number, generations: number, weight: number, crossover: number, detailed: number, prng: Prng,
): [number, number] {
  const members: number[] = [];
  const values: number[] = [];
  for (let i = 0; i < size; i++) {
    const x = plane.xMin() + prng.nextDouble() * (plane.xMax() - plane.xMin());
    const y = plane.yMin() + prng.nextDouble() * (plane.yMax() - plane.yMin());
    const member = plane.add(x, y);
    plane.probe(member);
    members.push(member);
    values.push(value(surface, x, y));
  }
  record(chart, t, 0, values);

  for (let generation = 1; generation <= generations; generation++) {
    t.set('generation', generation);
    for (let target = 0; target < size; target++) {
      if (generation > detailed) {
        t.pause(); // the steps below still happen, but are no longer recorded
      }
      plane.mark(members[target], 'active');
      const [base, first, second] = pickDonors(prng, size, target);

      // Mutation: start from one donor and add a scaled copy of the step between the other two.
      const baseX = plane.x(members[base]);
      const baseY = plane.y(members[base]);
      const firstX = plane.x(members[first]);
      const firstY = plane.y(members[first]);
      const secondX = plane.x(members[second]);
      const secondY = plane.y(members[second]);
      const mutantX = baseX + weight * (firstX - secondX);
      const mutantY = baseY + weight * (firstY - secondY);
      plane.path('difference', [[secondX, secondY], [firstX, firstY]]);
      plane.path('mutation', [[baseX, baseY], [mutantX, mutantY]], false, 'active');

      // Crossover: the trial takes each coordinate from the mutant with probability
      // `crossover`, and otherwise from the target. One coordinate, chosen at random,
      // always comes from the mutant, so the trial is never a copy of the target.
      const forced = prng.nextInt(2);
      const chanceX = prng.nextDouble();
      const chanceY = prng.nextDouble();
      let trialX = forced === 0 || chanceX < crossover ? mutantX : plane.x(members[target]);
      let trialY = forced === 1 || chanceY < crossover ? mutantY : plane.y(members[target]);
      // A trial that would leave the map is held at its edge.
      trialX = Math.min(Math.max(trialX, plane.xMin()), plane.xMax());
      trialY = Math.min(Math.max(trialY, plane.yMin()), plane.yMax());
      const trial = plane.add(trialX, trialY, 'trial');
      plane.probe(trial);
      const trialValue = value(surface, trialX, trialY);
      plane.remove(trial);
      plane.mark(members[target], 'idle');
      t.resume();

      // Selection: the target moves to the trial's position if that is at least as good.
      if (trialValue <= values[target]) {
        plane.move(members[target], trialX, trialY);
        values[target] = trialValue;
      }
    }

    if (generation === Math.min(detailed, generations)) {
      plane.path('difference', []);
      plane.path('mutation', []);
      if (generations > detailed) {
        t.note('Later generations repeat these steps. From here on only the members that move are shown');
      }
    }
    record(chart, t, generation, values);
  }

  const best = lowest(values);
  plane.mark(members[best], 'path');
  return [plane.x(members[best]), plane.y(members[best])];
}

interface Input {
  surface: Surface;
  plane: PlaneSpec;
  population: number;
  generations: number;
  weight: number;
  crossover: number;
  detailed_generations: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  const surface = input.surface;
  const plane = t.plane('landscape', input.plane);
  plane.setField(41, 41, (x, y) => value(surface, x, y));
  t.note('Lower is better: the population is looking for the lowest ground');
  const chart = t.plot('value', ['best', 'mean'], 'generation', 'value');
  differentialEvolution(
    plane, chart, t, surface, input.population, input.generations,
    input.weight, input.crossover, input.detailed_generations, new Prng(input.seed),
  );
}
