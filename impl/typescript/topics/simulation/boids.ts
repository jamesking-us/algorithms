// Boids: a flock from three local rules, each boid steering by the neighbours it can see.
//
// Separation: move away from neighbours that are too close. Alignment: match the neighbours'
// average velocity. Cohesion: move towards the neighbours' average position. Every boid works out
// its new velocity from the flock as it was, then all of them move at once. The box wraps around:
// a boid that leaves on one side comes back on the other.
import { Prng, fmath, type PlaneSpec, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

const TAU = 6.283185307179586;

/** The shorter way across a box that wraps around: a difference between -size/2 and size/2. */
function wrapped(d: number, size: number): number {
  if (d > size / 2.0) {
    return d - size;
  }
  if (d < -size / 2.0) {
    return d + size;
  }
  return d;
}

/** A coordinate that has left the box, brought back in on the other side. */
function inside(p: number, low: number, high: number): number {
  if (p >= high) {
    return p - (high - low);
  }
  if (p < low) {
    return p + (high - low);
  }
  return p;
}

class Flock {
  speed: number;
  width: number;
  height: number;
  x: number[] = [];
  y: number[] = [];
  vx: number[] = [];
  vy: number[] = [];
  points: number[] = [];

  /** `count` boids at random places, flying in random directions. */
  constructor(plane: TracedPlane, count: number, speed: number, prng: Prng) {
    this.speed = speed;
    this.width = plane.xMax() - plane.xMin();
    this.height = plane.yMax() - plane.yMin();
    for (let k = 0; k < count; k++) {
      const x = plane.xMin() + prng.nextDouble() * this.width;
      const y = plane.yMin() + prng.nextDouble() * this.height;
      const vx = (2.0 * prng.nextDouble() - 1.0) * speed;
      const vy = (2.0 * prng.nextDouble() - 1.0) * speed;
      this.x.push(x);
      this.y.push(y);
      this.vx.push(vx);
      this.vy.push(vy);
      this.points.push(plane.add(x, y));
    }
  }

  /** The new velocity of boid i, from the boids within `sight`. Also returns those neighbours. */
  steer(i: number, sight: number, personal: number, weights: number[]): [number, number, number[]] {
    const [separation, alignment, cohesion] = weights;
    const neighbours: number[] = [];
    let awayX = 0.0; // pushes away from boids closer than `personal`
    let awayY = 0.0;
    let towardX = 0.0; // the sum of the offsets to the neighbours
    let towardY = 0.0;
    let headingX = 0.0; // the sum of the neighbours' velocities
    let headingY = 0.0;
    for (let j = 0; j < this.x.length; j++) {
      if (j === i) {
        continue;
      }
      const dx = wrapped(this.x[j] - this.x[i], this.width);
      const dy = wrapped(this.y[j] - this.y[i], this.height);
      const d2 = dx * dx + dy * dy; // squared distances: no square root needed to compare them
      if (d2 < sight * sight) {
        neighbours.push(j);
        towardX += dx;
        towardY += dy;
        headingX += this.vx[j];
        headingY += this.vy[j];
        if (d2 < personal * personal) {
          awayX -= dx;
          awayY -= dy;
        }
      }
    }
    let vx = this.vx[i] + separation * awayX;
    let vy = this.vy[i] + separation * awayY;
    if (neighbours.length > 0) {
      const count = neighbours.length;
      vx += alignment * (headingX / count - this.vx[i]) + cohesion * (towardX / count);
      vy += alignment * (headingY / count - this.vy[i]) + cohesion * (towardY / count);
    }
    return [vx, vy, neighbours];
  }

  /** Keep the direction, at cruising speed: boids turn, but neither stop nor race. */
  cruise(vx: number, vy: number): [number, number] {
    const speed2 = vx * vx + vy * vy;
    if (speed2 === 0.0) {
      return [vx, vy];
    }
    const scale = this.speed / Math.sqrt(speed2);
    return [vx * scale, vy * scale];
  }

  /** How well the flock is aligned: the length of the summed velocities over the summed speeds, 0 to 1. */
  order(): number {
    let sumX = 0.0;
    let sumY = 0.0;
    let total = 0.0;
    for (let i = 0; i < this.x.length; i++) {
      sumX += this.vx[i];
      sumY += this.vy[i];
      total += Math.sqrt(this.vx[i] * this.vx[i] + this.vy[i] * this.vy[i]);
    }
    return total > 0.0 ? Math.sqrt(sumX * sumX + sumY * sumY) / total : 0.0;
  }
}

interface PredatorSpec {
  at: [number, number];
  velocity: [number, number];
  fear: number;
  flee: number;
}

/** A hunter that flies straight across the box. Boids within `fear` of it flee. */
class Predator {
  x: number;
  y: number;
  vx: number;
  vy: number;
  fear: number;
  flee: number;

  constructor(spec: PredatorSpec) {
    [this.x, this.y] = spec.at;
    [this.vx, this.vy] = spec.velocity;
    this.fear = spec.fear;
    this.flee = spec.flee;
  }
}

/** Sixteen points round a circle, to show how far a boid can see. */
function sightCircle(x: number, y: number, radius: number): [number, number][] {
  const points: [number, number][] = [];
  for (let k = 0; k < 16; k++) {
    points.push([x + radius * fmath.cos((TAU * k) / 16), y + radius * fmath.sin((TAU * k) / 16)]);
  }
  return points;
}

/** Run the flock for `frames` frames. Boid 0 is highlighted, with the neighbours it can see. */
function boids(
  plane: TracedPlane,
  chart: TracedPlot,
  t: Tracer,
  flock: Flock,
  frames: number,
  sight: number,
  personal: number,
  weights: number[],
  predator: Predator | null,
): void {
  plane.mark(flock.points[0], 'active');
  let seen: number[] = [];
  const hunter = predator !== null ? plane.add(predator.x, predator.y, 'predator', 'diamond') : -1;
  plane.path('sight', sightCircle(flock.x[0], flock.y[0], sight), true, 'active');
  chart.add('order', 0, flock.order());
  for (let frame = 1; frame <= frames; frame++) {
    t.set('frame', frame);
    const newVx: number[] = [];
    const newVy: number[] = [];
    for (let i = 0; i < flock.x.length; i++) {
      let [vx, vy, neighbours] = flock.steer(i, sight, personal, weights);
      if (predator !== null) {
        const dx = wrapped(predator.x - flock.x[i], flock.width);
        const dy = wrapped(predator.y - flock.y[i], flock.height);
        if (dx * dx + dy * dy < predator.fear * predator.fear) {
          vx -= predator.flee * dx; // flee: steer straight away from the predator
          vy -= predator.flee * dy;
        }
      }
      [vx, vy] = flock.cruise(vx, vy);
      newVx.push(vx);
      newVy.push(vy);
      if (i === 0 && (seen.length > 0 || neighbours.length > 0)) {
        plane.markAll(seen, 'idle');
        seen = neighbours.map((j) => flock.points[j]);
        plane.markAll(seen, 'frontier');
      }
    }
    // Every boid has decided; now they all move.
    for (let i = 0; i < flock.x.length; i++) {
      flock.vx[i] = newVx[i];
      flock.vy[i] = newVy[i];
      flock.x[i] = inside(flock.x[i] + flock.vx[i], plane.xMin(), plane.xMax());
      flock.y[i] = inside(flock.y[i] + flock.vy[i], plane.yMin(), plane.yMax());
      plane.move(flock.points[i], flock.x[i], flock.y[i]);
    }
    plane.path('sight', sightCircle(flock.x[0], flock.y[0], sight), true, 'active');
    if (predator !== null) {
      predator.x = inside(predator.x + predator.vx, plane.xMin(), plane.xMax());
      predator.y = inside(predator.y + predator.vy, plane.yMin(), plane.yMax());
      plane.move(hunter, predator.x, predator.y);
    }
    chart.add('order', frame, flock.order());
  }
}

interface Input {
  plane: PlaneSpec;
  boids: number;
  speed: number;
  sight: number;
  personal: number;
  frames: number;
  separation: number;
  alignment: number;
  cohesion: number;
  seed: number;
  predator?: PredatorSpec;
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('box', input.plane);
  const chart = t.plot('alignment', ['order'], 'frame', 'order, 0 to 1');
  const flock = new Flock(plane, input.boids, input.speed, new Prng(input.seed));
  const weights = [input.separation, input.alignment, input.cohesion];
  const predator = input.predator !== undefined ? new Predator(input.predator) : null;
  boids(plane, chart, t, flock, input.frames, input.sight, input.personal, weights, predator);
}
