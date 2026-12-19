// Self-organising map: a chain of units on the plane, each pulled towards the samples it wins and dragging its neighbours along.
//
// The units are numbered along the chain. For each sample, the unit closest to it (the winner, or best
// matching unit) moves part of the way towards it, and so do the units near the winner along the chain,
// by less the further along they are. The neighbourhood and the step size both shrink as training goes on:
// first the chain as a whole unfolds over the data, then each unit settles on its own patch.
import { Prng, fmath, type PlaneSpec, type TracedPlane, type Tracer } from '#algoviz';

/** The index of the unit closest to the sample; the earliest one if several are equally close. */
function winner(plane: TracedPlane, units: number[], sample: number): number {
  let best = 0;
  let bestDistance = 0.0;
  for (let u = 0; u < units.length; u++) {
    const dx = plane.x(units[u]) - plane.x(sample);
    const dy = plane.y(units[u]) - plane.y(sample);
    const distance = dx * dx + dy * dy; // squared: the order is the same and no square root is needed
    if (u === 0 || distance < bestDistance) {
      best = u;
      bestDistance = distance;
    }
  }
  return best;
}

function chain(plane: TracedPlane, units: number[]): [number, number][] {
  return units.map((unit): [number, number] => [plane.x(unit), plane.y(unit)]);
}

/** Present `steps` random samples. Rate and neighbourhood width go from their first value to their second. */
function train(
  plane: TracedPlane,
  t: Tracer,
  units: number[],
  samples: number[],
  steps: number,
  rate: number[],
  width: number[],
  prng: Prng,
): void {
  let reach = -1;
  for (let step = 0; step < steps; step++) {
    const progress = step / steps;
    const learningRate = rate[0] + (rate[1] - rate[0]) * progress;
    const sigma = width[0] + (width[1] - width[0]) * progress;
    // Units more than two widths along the chain from the winner are left alone.
    let limit = 0;
    while ((limit + 1) * (limit + 1) <= 4.0 * sigma * sigma && limit + 1 < units.length) {
      limit += 1;
    }
    if (limit !== reach) {
      reach = limit;
      t.set('neighbourhood', reach);
    }

    const sample = samples[prng.nextInt(samples.length)];
    const best = winner(plane, units, sample);
    plane.pair(sample, units[best]);
    for (let u = Math.max(0, best - reach); u < Math.min(units.length, best + reach + 1); u++) {
      const d = u - best;
      const pull = learningRate * fmath.exp(-(d * d) / (2.0 * sigma * sigma));
      const x = plane.x(units[u]);
      const y = plane.y(units[u]);
      plane.move(units[u], x + pull * (plane.x(sample) - x), y + pull * (plane.y(sample) - y));
    }
    plane.path('chain', chain(plane, units));
  }
}

interface Input {
  plane: PlaneSpec;
  samples: [number, number][];
  seed: number;
  units: number;
  steps: number;
  rate: number[];
  width: number[];
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('data', input.plane);
  const samples: number[] = [];
  for (const [x, y] of input.samples) {
    samples.push(plane.add(x, y));
  }
  const prng = new Prng(input.seed);

  // The units start in a small random cluster in the middle of the plane.
  const centreX = (plane.xMin() + plane.xMax()) / 2.0;
  const centreY = (plane.yMin() + plane.yMax()) / 2.0;
  const spread = (plane.xMax() - plane.xMin()) / 10.0;
  const units: number[] = [];
  for (let u = 0; u < input.units; u++) {
    const x = centreX + (prng.nextDouble() - 0.5) * spread;
    const y = centreY + (prng.nextDouble() - 0.5) * spread;
    const unit = plane.add(x, y, String(u + 1), 'diamond');
    plane.group(unit, 0);
    units.push(unit);
  }
  plane.path('chain', chain(plane, units));
  train(plane, t, units, samples, input.steps, input.rate, input.width, prng);
}
