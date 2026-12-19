// Particle filter: locate a robot in a corridor by keeping many guesses, weighting them by what it senses and resampling.
//
// The robot knows the map, where the doors are, but not where it starts. Each particle is a guess at its
// position. Every step repeats three things. Move: each particle moves as the robot says it moved, plus some
// random slip. Weight: the robot measures its distance to the nearest door, and each particle is weighted by
// how likely that reading would be if the robot stood where the particle is. Resample: a new set of particles
// is drawn from the old, each chosen with probability proportional to its weight, so unlikely guesses die out
// and likely ones multiply.
import { Prng, fmath, type PlaneSpec, type Tracer } from '#algoviz';

/** The distance from x to the closest door. */
function nearestDoor(doors: number[], x: number): number {
  let best = -1.0;
  for (const door of doors) {
    const d = door > x ? door - x : x - door;
    if (best < 0.0 || d < best) {
      best = d;
    }
  }
  return best;
}

/** How likely the reading is from position x: a bell curve around the true distance to the nearest door. */
function likelihood(doors: number[], x: number, reading: number, noise: number): number {
  const error = reading - nearestDoor(doors, x);
  return fmath.exp(-(error * error) / (2.0 * noise * noise));
}

/** Systematic resampling: n evenly spaced pointers, one random offset, walked along the running total of weights. */
function resample(weights: number[], prng: Prng): number[] {
  const n = weights.length;
  let total = 0.0;
  for (const w of weights) {
    total += w;
  }
  const step = total / n;
  let pointer = prng.nextDouble() * step;
  const chosen: number[] = [];
  let running = weights[0];
  let i = 0;
  for (let k = 0; k < n; k++) {
    while (pointer > running && i < n - 1) {
      i += 1;
      running += weights[i];
    }
    chosen.push(i);
    pointer += step;
  }
  return chosen;
}

interface Input {
  plane: PlaneSpec;
  doors: number[];
  seed: number;
  particles: number;
  sensor_noise: number;
  motion_noise: number;
  start: number;
  resample: boolean;
  moves: number[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('target', 'Robot');
  t.legend('path', 'Door');
  const plane = t.plane('corridor', input.plane);
  const length = plane.xMax();
  const doors = input.doors;
  for (let d = 0; d < doors.length; d++) {
    plane.path('door ' + String(d + 1), [[doors[d], 0.0], [doors[d], plane.yMax()]], false, 'path');
  }
  const prng = new Prng(input.seed);
  const count = input.particles;
  const noise = input.sensor_noise;
  const slip = input.motion_noise;

  // With no idea where the robot is, the particles start spread evenly along the corridor, all equally likely.
  // A particle's height on the picture is its weight, as a fraction of the heaviest one's.
  let xs: number[] = [];
  let weights: number[] = [];
  const particles: number[] = [];
  for (let k = 0; k < count; k++) {
    const x = ((k + 0.5) * length) / count;
    xs.push(x);
    weights.push(1.0);
    particles.push(plane.add(x, 1.0));
  }
  let robotX = input.start;
  const robot = plane.add(robotX, 0.0, 'robot', 'diamond');
  plane.mark(robot, 'target');
  if (!input.resample) {
    t.note('Without resampling the particles never move to where the evidence points; only their weights change');
  }

  for (let step = 1; step < input.moves.length + 1; step++) {
    t.set('step', step);
    // Move: the robot moves, and every particle makes the same move with its own random slip.
    const move = input.moves[step - 1];
    robotX = robotX + move;
    plane.move(robot, robotX, 0.0);
    for (let k = 0; k < count; k++) {
      const slipK = prng.nextGaussian() * slip;
      const x = Math.min(Math.max(xs[k] + move + slipK, 0.0), length);
      xs[k] = x;
      plane.move(particles[k], x, weights[k]);
    }

    // Weight: the robot reads its distance to the nearest door, with noise, and each weight is
    // multiplied by how well its particle explains the reading.
    const error = prng.nextGaussian() * noise;
    const reading = Math.max(nearestDoor(doors, robotX) + error, 0.0);
    t.set('reading', reading);
    let heaviest = 0.0;
    for (let k = 0; k < count; k++) {
      weights[k] = weights[k] * likelihood(doors, xs[k], reading, noise);
      if (weights[k] > heaviest) {
        heaviest = weights[k];
      }
    }
    if (heaviest === 0.0) {
      t.note('No particle explains the reading at all; the weights are reset to equal');
      heaviest = 1.0;
      weights = new Array<number>(count).fill(1.0);
    }
    let total = 0.0;
    let squares = 0.0;
    let estimate = 0.0;
    for (let k = 0; k < count; k++) {
      weights[k] = weights[k] / heaviest; // only the ratios matter; this keeps them from underflowing
      plane.move(particles[k], xs[k], weights[k]);
      total += weights[k];
      squares += weights[k] * weights[k];
      estimate += weights[k] * xs[k];
    }
    t.set('estimate', estimate / total);
    t.set('effective particles', (total * total) / squares);

    // Resample: draw a new generation in proportion to the weights; they all weigh the same again.
    if (input.resample) {
      const chosen = resample(weights, prng);
      const old = xs;
      xs = chosen.map((i) => old[i]);
      weights = new Array<number>(count).fill(1.0);
      for (let k = 0; k < count; k++) {
        plane.move(particles[k], xs[k], 1.0);
      }
    }
  }
}
