// Hamiltonian Monte Carlo: draw samples from a density by sliding across it like a frictionless puck.
//
// The density p(q) becomes a landscape of height U(q) = -log p(q). Each step gives the puck a random push (a momentum
// drawn from a normal distribution), follows its motion for L leapfrog steps of size eps, and accepts the end point
// with probability exp(H_start - H_end), where H = U(q) + |momentum|^2 / 2 is the total energy. Exact motion keeps H
// fixed, so almost every proposal is accepted however far it travels; the leapfrog's error decides the rest. A
// random-walk Metropolis-Hastings chain runs on the same density for comparison.
import { Prng, fmath, type PlaneSpec, type Tracer } from '#algoviz';

interface TargetSpec {
  kind: string;
  rho: number;
  bend: number;
  width: number;
}

/** -log of an unnormalised density on the plane, and its gradient. */
class Target {
  readonly banana: boolean;
  readonly rho: number;
  readonly bend: number;
  readonly width: number;

  constructor(spec: TargetSpec) {
    this.banana = spec.kind === 'banana';
    this.rho = !this.banana ? spec.rho : 0.0;
    this.bend = this.banana ? spec.bend : 0.0;
    this.width = this.banana ? spec.width : 1.0;
  }

  /** U(x, y). A correlated normal: (x² - 2ρxy + y²) / (2(1 - ρ²)). A banana: x²/2 + (y - b(x² - 1))² / (2w²). */
  energy(x: number, y: number): number {
    if (this.banana) {
      const bent = y - this.bend * (x * x - 1.0);
      return (x * x) / 2.0 + (bent * bent) / (2.0 * this.width * this.width);
    }
    return (x * x - 2.0 * this.rho * x * y + y * y) / (2.0 * (1.0 - this.rho * this.rho));
  }

  gradient(x: number, y: number): number[] {
    if (this.banana) {
      const bent = (y - this.bend * (x * x - 1.0)) / (this.width * this.width);
      return [x - 2.0 * this.bend * x * bent, bent];
    }
    const scale = 1.0 - this.rho * this.rho;
    return [(x - this.rho * y) / scale, (y - this.rho * x) / scale];
  }

  density(x: number, y: number): number {
    return fmath.exp(-this.energy(x, y));
  }
}

/** A half step of momentum, then alternating full steps of position and momentum, then a last half step.
 * Returns the positions visited and the final momentum. */
function leapfrog(
  target: Target,
  x: number,
  y: number,
  px: number,
  py: number,
  eps: number,
  steps: number,
): [[number, number][], number, number] {
  const path: [number, number][] = [[x, y]];
  let slope = target.gradient(x, y);
  px -= (eps / 2.0) * slope[0];
  py -= (eps / 2.0) * slope[1];
  for (let step = 0; step < steps; step++) {
    x += eps * px;
    y += eps * py;
    path.push([x, y]);
    slope = target.gradient(x, y);
    if (step < steps - 1) {
      px -= eps * slope[0];
      py -= eps * slope[1];
    }
  }
  px -= (eps / 2.0) * slope[0];
  py -= (eps / 2.0) * slope[1];
  return [path, px, py];
}

/** Accept with probability min(1, exp(logRatio)). A uniform number is drawn every time, accepted or not. */
function accepted(prng: Prng, logRatio: number): boolean {
  const u = prng.nextDouble();
  return logRatio >= 0.0 || u < fmath.exp(logRatio);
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

/** The average distance from one sample to the next; a rejection counts as a jump of zero. */
function meanJump(xs: number[], ys: number[]): number {
  let total = 0.0;
  for (let k = 1; k < xs.length; k++) {
    const dx = xs[k] - xs[k - 1];
    const dy = ys[k] - ys[k - 1];
    total += squareRoot(dx * dx + dy * dy);
  }
  return total / (xs.length - 1);
}

/** The correlation between each sample's x and the next one's: near 1 means the chain barely moves. */
function lagOne(values: number[]): number {
  let mean = 0.0;
  for (const v of values) {
    mean += v;
  }
  mean /= values.length;
  let top = 0.0;
  let bottom = 0.0;
  for (let k = 0; k < values.length; k++) {
    bottom += (values[k] - mean) * (values[k] - mean);
    if (k > 0) {
      top += (values[k] - mean) * (values[k - 1] - mean);
    }
  }
  return bottom > 0.0 ? top / bottom : 1.0;
}

/** A non-negative number as text with one decimal, the same in every language. */
function onePlace(x: number): string {
  const tenths = Math.trunc(x * 10.0 + 0.5);
  return `${Math.floor(tenths / 10)}.${tenths % 10}`;
}

interface Input {
  seed: number;
  target: TargetSpec;
  eps: number;
  steps: number;
  walk: number;
  samples: number;
  plane: PlaneSpec;
  start: number[];
}

export function run(input: Input, t: Tracer): void {
  const prng = new Prng(input.seed);
  const target = new Target(input.target);
  const eps = input.eps;
  const steps = input.steps;
  const walk = input.walk;
  const samples = input.samples;
  t.legend('path', 'Accepted trajectory');
  t.legend('rejected', 'Rejected trajectory');

  const plane = t.plane('target density', input.plane);
  plane.setField(31, 31, (x, y) => target.density(x, y));
  const chart = t.plot('x of each sample', ['HMC', 'random walk'], 'sample', 'x');
  const hx = [input.start[0]];
  const hy = [input.start[1]];
  const wx = [input.start[0]];
  const wy = [input.start[1]];
  const hmcPoints = [plane.add(hx[0], hy[0])];
  plane.group(hmcPoints[0], 0);
  let hmcAccepted = 0;
  let walkAccepted = 0;
  let worst = 0.0;
  t.set('step size', eps);
  t.set('leapfrog steps', steps);
  for (let n = 1; n <= samples; n++) {
    // HMC: a random push, a simulated slide, then accept or reject the end of the slide.
    let x = hx[hx.length - 1];
    let y = hy[hy.length - 1];
    let px = prng.nextGaussian();
    let py = prng.nextGaussian();
    const start = target.energy(x, y) + (px * px + py * py) / 2.0;
    let path: [number, number][];
    [path, px, py] = leapfrog(target, x, y, px, py, eps, steps);
    const endX = path[path.length - 1][0];
    const endY = path[path.length - 1][1];
    const end = target.energy(endX, endY) + (px * px + py * py) / 2.0;
    const error = end - start;
    t.set('energy error', error);
    if ((error >= 0.0 ? error : -error) > (worst >= 0.0 ? worst : -worst)) {
      worst = error;
    }
    if (accepted(prng, start - end)) {
      plane.path('trajectory', path, false, 'path');
      hmcPoints.push(plane.add(endX, endY));
      plane.group(hmcPoints[hmcPoints.length - 1], 0);
      hx.push(endX);
      hy.push(endY);
      hmcAccepted += 1;
    } else {
      plane.path('trajectory', path, false, 'rejected');
      hx.push(x);
      hy.push(y);
    }
    chart.add('HMC', n, hx[hx.length - 1]);

    // Random-walk Metropolis-Hastings: a small random step, kept with probability p(new) / p(old).
    x = wx[wx.length - 1];
    y = wy[wy.length - 1];
    const dx = prng.nextGaussian();
    const dy = prng.nextGaussian();
    const newX = x + walk * dx;
    const newY = y + walk * dy;
    if (accepted(prng, target.energy(x, y) - target.energy(newX, newY))) {
      plane.group(plane.add(newX, newY, null, 'diamond'), 1);
      wx.push(newX);
      wy.push(newY);
      walkAccepted += 1;
    } else {
      wx.push(x);
      wy.push(y);
    }
    chart.add('random walk', n, wx[wx.length - 1]);
  }

  const table = t.table('chains', ['HMC', 'random walk'], ['accepted %', 'mean jump', 'lag-1 correlation of x']);
  table.set(0, 0, Math.floor((100 * hmcAccepted) / samples));
  table.set(1, 0, Math.floor((100 * walkAccepted) / samples));
  const hmcJump = meanJump(hx, hy);
  const walkJump = meanJump(wx, wy);
  table.setReal(0, 1, hmcJump);
  table.setReal(1, 1, walkJump);
  table.setReal(0, 2, lagOne(hx));
  table.setReal(1, 2, lagOne(wx));
  t.set('largest energy error', worst);
  if (hmcAccepted * 2 < samples) {
    t.note(`Only ${hmcAccepted} of ${samples} trajectories accepted: with steps this large the leapfrog does not keep the energy, the error grows, and exp(H_start - H_end) is tiny`);
  } else if (walkJump === 0.0) {
    t.note('Every random-walk proposal was rejected: that chain never left its starting point');
  } else if (hmcJump > 2.0 * walkJump) {
    t.note(`Each HMC sample costs ${steps} gradient evaluations but moves on average ${onePlace(hmcJump / walkJump)} times as far as a random-walk step`);
  } else {
    t.note(`With L = ${steps} the slide is too short to go anywhere: HMC moves barely further than the random walk, and its samples stay strongly correlated`);
  }
}
