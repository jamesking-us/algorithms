// The (1+1) evolution strategy: one parent, one mutated child per generation, and the better survives.
//
// The child is the parent plus Gaussian noise of standard deviation sigma, the step size. The
// step size adapts by the one-fifth success rule: after a success it grows by a factor `grow`,
// after a failure it shrinks by grow^(1/4). It settles where about one child in five succeeds:
// long steps while the way ahead is easy, short ones near the minimum.
import { Prng, fmath, type PlaneSpec, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

const LN10 = 2.302585092994046;
const RING = 24; // corners of the polygon drawn for the circle of radius sigma

// A surface is [cx, cy, stretch, bend]. With dx = x − cx,
// f = dx² + stretch·(y − cy − bend·dx²)²: a round bowl when stretch is 1 and bend 0,
// a long valley bent into a parabola otherwise. Its minimum is 0, at (cx, cy).
type Surface = number[];

/** The function to minimise. Lower is better. */
function value(s: Surface, x: number, y: number): number {
  const [cx, cy, stretch, bend] = s;
  const dx = x - cx;
  const r = y - cy - bend * dx * dx;
  return dx * dx + stretch * r * r;
}

function log10(v: number): number {
  return fmath.log(Math.max(v, 1e-30)) / LN10;
}

/** Draw the circle of radius sigma round the parent: most children land within it. */
function showReach(plane: TracedPlane, ring: [number, number][], x: number, y: number, sigma: number): void {
  plane.path('step size', ring.map(([c, s]) => [x + sigma * c, y + sigma * s]), true, 'frontier');
}

/** Run the strategy for a number of generations. Returns the final parent. */
export function evolve(
  plane: TracedPlane, chart: TracedPlot, t: Tracer, s: Surface, start: number[], sigma: number, grow: number,
  generations: number, prng: Prng,
): [number, number] {
  const shrink = fmath.exp(-fmath.log(grow) / 4.0); // grow^(-1/4): four failures undo one success
  const ring: [number, number][] = [];
  for (let k = 0; k < RING; k++) {
    ring.push([fmath.cos(2.0 * fmath.PI * k / RING), fmath.sin(2.0 * fmath.PI * k / RING)]);
  }
  let [x, y] = start;
  let here = value(s, x, y);
  const parent = plane.add(x, y, 'parent');
  plane.path('trail', [[x, y]], false, 'path');
  showReach(plane, ring, x, y, sigma);
  chart.add('value', 0, log10(here));
  chart.add('step size', 0, log10(sigma));
  let successes = 0;

  for (let generation = 1; generation <= generations; generation++) {
    const cx = x + sigma * prng.nextGaussian();
    const cy = y + sigma * prng.nextGaussian();
    const child = plane.add(cx, cy, 'child');
    plane.probe(child);
    const there = value(s, cx, cy);
    if (there <= here) { // the child is at least as good: it replaces the parent, and the steps grow
      [x, y, here] = [cx, cy, there];
      plane.move(parent, x, y);
      plane.extend('trail', x, y);
      successes += 1;
      t.set('successes', successes);
      sigma = sigma * grow;
    } else { // the parent survives, and the steps shrink
      plane.mark(child, 'rejected');
      sigma = sigma * shrink;
    }
    plane.remove(child);
    t.set('sigma', sigma);
    showReach(plane, ring, x, y, sigma);
    chart.add('value', generation, log10(here));
    chart.add('step size', generation, log10(sigma));
  }

  plane.mark(parent, 'done');
  t.set('success rate', generations > 0 ? successes / generations : 0.0);
  return [x, y];
}

interface Input {
  surface: Surface;
  plane: PlaneSpec;
  start: number[];
  sigma: number;
  grow: number;
  generations: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  const s = input.surface;
  const plane = t.plane('landscape', input.plane);
  plane.setField(41, 41, (x, y) => fmath.log(1.0 + value(s, x, y)));
  t.legend('path', 'Parent\'s trail');
  t.legend('frontier', 'Circle of radius sigma');
  t.legend('rejected', 'Worse child');
  t.legend('done', 'Final parent');
  t.note('The colours show log(1 + f), lower is better');
  const chart = t.plot('progress', ['value', 'step size'], 'generation', 'log₁₀');
  evolve(plane, chart, t, s, input.start, input.sigma, input.grow, input.generations,
    new Prng(input.seed));
}
