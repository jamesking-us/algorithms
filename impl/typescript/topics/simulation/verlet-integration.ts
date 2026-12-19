// Verlet integration: step a simulation forward from the last two positions instead of position and velocity.
//
// Newton's law gives each particle an acceleration a(x). Verlet's rule finds the next position from the
// current one and the one before: x_next = 2x - x_prev + a(x) dt^2. Velocities are never stored; when they
// are wanted, they come from positions: (x_next - x_prev) / (2 dt). The rule is time-reversible and keeps
// the energy of a spring or orbit from drifting, where forward Euler (x += v dt, v += a dt) gains energy
// every step. Because it works on positions, constraints are easy: move the particles back to where they
// should be, and the velocities follow.
import type { PlaneSpec, TracedPlane, TracedPlot, Tracer } from '#algoviz';

type Point = [number, number];

/** The positions as pairs, for a path. */
function zip(xs: number[], ys: number[]): Point[] {
  return xs.map((x, i) => [x, ys[i]]);
}

/** A particle on a spring to the origin (acceleration -x), stepped by forward Euler and by Verlet side by side.
 * The energy is half the speed squared plus half the distance squared. */
function oscillator(plane: TracedPlane, chart: TracedPlot, start: Point, velocity: Point, dt: number, steps: number): void {
  let [ex, ey] = start; // Euler keeps position and velocity
  let [evx, evy] = velocity;
  const euler = plane.add(ex, ey, 'Euler');
  plane.mark(euler, 'active');
  plane.path('Euler path', [[ex, ey]], false, 'active');
  chart.add('Euler', 0, 0.5 * (evx * evx + evy * evy) + 0.5 * (ex * ex + ey * ey));
  let [x, y] = start; // Verlet keeps this position and the one before, found by a Taylor step back in time
  let px = x - velocity[0] * dt + 0.5 * -x * dt * dt;
  let py = y - velocity[1] * dt + 0.5 * -y * dt * dt;
  const verlet = plane.add(x, y, 'Verlet');
  plane.mark(verlet, 'tree');
  plane.path('Verlet path', [[x, y]], false, 'tree');
  for (let step = 1; step <= steps; step++) {
    let ax = -ex; // forward Euler: move with the old velocity, then update it with the old force
    let ay = -ey;
    [ex, ey] = [ex + evx * dt, ey + evy * dt];
    [evx, evy] = [evx + ax * dt, evy + ay * dt];
    plane.move(euler, ex, ey);
    plane.extend('Euler path', ex, ey);
    chart.add('Euler', step, 0.5 * (evx * evx + evy * evy) + 0.5 * (ex * ex + ey * ey));
    ax = -x; // Verlet
    ay = -y;
    const nx = 2.0 * x - px + ax * dt * dt;
    const ny = 2.0 * y - py + ay * dt * dt;
    const vx = (nx - px) / (2.0 * dt); // the velocity at the current position, from its neighbours in time
    const vy = (ny - py) / (2.0 * dt);
    chart.add('Verlet', step - 1, 0.5 * (vx * vx + vy * vy) + 0.5 * (x * x + y * y));
    [px, py, x, y] = [x, y, nx, ny];
    plane.move(verlet, x, y);
    plane.extend('Verlet path', x, y);
  }
}

/** Acceleration of every particle: springs of rest length 0 to each neighbour, and gravity. */
function chainForces(xs: number[], ys: number[], stiffness: number, gravity: number): [number[], number[]] {
  const n = xs.length;
  const ax = new Array<number>(n).fill(0.0);
  const ay = new Array<number>(n).fill(-gravity);
  for (let i = 0; i < n - 1; i++) {
    const fx = stiffness * (xs[i + 1] - xs[i]);
    const fy = stiffness * (ys[i + 1] - ys[i]);
    ax[i] += fx;
    ay[i] += fy;
    ax[i + 1] -= fx;
    ay[i + 1] -= fy;
  }
  return [ax, ay];
}

/** Energy stored in the springs plus height energy of every particle. */
function chainPotential(xs: number[], ys: number[], stiffness: number, gravity: number): number {
  let total = 0.0;
  for (let i = 0; i < xs.length - 1; i++) {
    const dx = xs[i + 1] - xs[i];
    const dy = ys[i + 1] - ys[i];
    total += 0.5 * stiffness * (dx * dx + dy * dy);
  }
  for (const y of ys) {
    total += gravity * y;
  }
  return total;
}

/** A chain of springs pinned at both ends, released straight and level. Energy is measured with central
 * differences, so it is the energy at the step before the newest positions. */
function chain(
  plane: TracedPlane,
  chart: TracedPlot,
  n: number,
  spacing: number,
  stiffness: number,
  gravity: number,
  dt: number,
  steps: number,
  showEvery: number,
): void {
  let xs = Array.from({ length: n }, (_, i) => i * spacing);
  let ys = new Array<number>(n).fill(0.0);
  const points = xs.map((x, i) => plane.add(x, ys[i]));
  plane.markAll([points[0], points[points.length - 1]], 'pivot');
  plane.markAll(points.slice(1, -1), 'done');
  plane.path('chain', zip(xs, ys));
  let [ax, ay] = chainForces(xs, ys, stiffness, gravity);
  let pxs = [...xs]; // released at rest: the previous positions are a Taylor step back in time
  let pys = [...ys];
  for (let i = 1; i < n - 1; i++) {
    pxs[i] = xs[i] - 0.5 * ax[i] * dt * dt;
    pys[i] = ys[i] - 0.5 * ay[i] * dt * dt;
  }
  for (let step = 1; step <= steps; step++) {
    [ax, ay] = chainForces(xs, ys, stiffness, gravity);
    const nxs = [...xs];
    const nys = [...ys];
    let kinetic = 0.0;
    for (let i = 1; i < n - 1; i++) {
      // the ends are pinned
      nxs[i] = 2.0 * xs[i] - pxs[i] + ax[i] * dt * dt;
      nys[i] = 2.0 * ys[i] - pys[i] + ay[i] * dt * dt;
      const vx = (nxs[i] - pxs[i]) / (2.0 * dt);
      const vy = (nys[i] - pys[i]) / (2.0 * dt);
      kinetic += 0.5 * (vx * vx + vy * vy);
    }
    if ((step - 1) % showEvery === 0) {
      const potential = chainPotential(xs, ys, stiffness, gravity);
      chart.add('kinetic', step - 1, kinetic);
      chart.add('potential', step - 1, potential);
      chart.add('total', step - 1, kinetic + potential);
    }
    [pxs, pys, xs, ys] = [xs, ys, nxs, nys];
    if (step % showEvery === 0 || step === steps) {
      for (let i = 1; i < n - 1; i++) {
        plane.move(points[i], xs[i], ys[i]);
      }
      plane.path('chain', zip(xs, ys));
    }
  }
}

/** A rope of n particles pinned at its left end, released level. Each link should keep its length; after
 * every Verlet step the links are pulled back towards it a few times (Jakobsen's relaxation, with his
 * square-root-free approximation of the correction). */
function rope(
  plane: TracedPlane,
  chart: TracedPlot,
  t: Tracer,
  n: number,
  length: number,
  gravity: number,
  dt: number,
  steps: number,
  iterations: number,
  showEvery: number,
): void {
  const xs = Array.from({ length: n }, (_, i) => i * length);
  const ys = new Array<number>(n).fill(0.0);
  const pxs = [...xs]; // released at rest
  const pys = [...ys];
  const points = xs.map((x, i) => plane.add(x, ys[i]));
  plane.mark(points[0], 'pivot');
  plane.markAll(points.slice(1), 'done');
  plane.path('rope', zip(xs, ys));
  let worst = 0.0;
  for (let step = 1; step <= steps; step++) {
    for (let i = 1; i < n; i++) {
      const nx = 2.0 * xs[i] - pxs[i];
      const ny = 2.0 * ys[i] - pys[i] - gravity * dt * dt;
      pxs[i] = xs[i];
      pys[i] = ys[i];
      xs[i] = nx;
      ys[i] = ny;
    }
    for (let k = 0; k < iterations; k++) {
      for (let i = 0; i < n - 1; i++) {
        const dx = xs[i + 1] - xs[i];
        const dy = ys[i + 1] - ys[i];
        // (L^2 / (d^2 + L^2) - 1/2) is close to (L - d) / (2d) when d is near L: half the stretch each
        const f = (length * length) / (dx * dx + dy * dy + length * length) - 0.5;
        if (i === 0) {
          // the pinned end does not move; the other end takes the whole correction
          xs[i + 1] += 2.0 * f * dx;
          ys[i + 1] += 2.0 * f * dy;
        } else {
          xs[i] -= f * dx;
          ys[i] -= f * dy;
          xs[i + 1] += f * dx;
          ys[i + 1] += f * dy;
        }
      }
    }
    let stretch = 0.0; // the worst link, as (d^2 - L^2) / L^2: about twice the relative stretch
    for (let i = 0; i < n - 1; i++) {
      const dx = xs[i + 1] - xs[i];
      const dy = ys[i + 1] - ys[i];
      const s = (dx * dx + dy * dy - length * length) / (length * length);
      stretch = Math.max(stretch, s, -s);
    }
    worst = Math.max(worst, stretch);
    if (step % showEvery === 0 || step === steps) {
      let kinetic = 0.0;
      let potential = 0.0;
      for (let i = 1; i < n; i++) {
        const vx = (xs[i] - pxs[i]) / dt; // Verlet's velocity: the last move over the time step
        const vy = (ys[i] - pys[i]) / dt;
        kinetic += 0.5 * (vx * vx + vy * vy);
        potential += gravity * ys[i];
      }
      for (let i = 1; i < n; i++) {
        plane.move(points[i], xs[i], ys[i]);
      }
      plane.path('rope', zip(xs, ys));
      chart.add('kinetic', step, kinetic);
      chart.add('potential', step, potential);
      chart.add('total', step, kinetic + potential);
      t.set('worst stretch', worst);
    }
  }
}

interface Input {
  system: string;
  plane: PlaneSpec;
  dt: number;
  steps: number;
  x: number;
  y: number;
  vx: number;
  vy: number;
  particles: number;
  spacing: number;
  stiffness: number;
  gravity: number;
  show_every: number;
  length: number;
  iterations: number;
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('plane', input.plane);
  const system = input.system;
  const dt = input.dt;
  t.set('dt', dt);
  if (system === 'oscillator') {
    t.legend('active', 'Forward Euler');
    t.legend('tree', 'Verlet');
    plane.add(0.0, 0.0, 'anchor', 'diamond');
    const chart = t.plot('energy', ['Verlet', 'Euler'], 'step', 'energy');
    oscillator(plane, chart, [input.x, input.y], [input.vx, input.vy], dt, input.steps);
    return;
  }
  t.legend('pivot', 'Pinned');
  t.legend('done', 'Particle');
  const chart = t.plot('energy', ['kinetic', 'potential', 'total'], 'step', 'energy');
  if (system === 'chain') {
    chain(plane, chart, input.particles, input.spacing, input.stiffness, input.gravity, dt, input.steps, input.show_every);
  } else {
    rope(plane, chart, t, input.particles, input.length, input.gravity, dt, input.steps, input.iterations, input.show_every);
  }
}
