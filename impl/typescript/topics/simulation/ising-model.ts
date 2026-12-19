// The Ising model: a lattice of spins, up or down, that prefer to agree with their neighbours, shaken by heat.
//
// Each spin s is +1 or -1 and the energy is E = -(sum of s_i * s_j over neighbouring pairs), so agreeing
// neighbours lower it. The lattice wraps round at the edges. The Metropolis algorithm samples the states a
// magnet at temperature T visits: pick a random spin and work out the change dE that flipping it would make.
// Flip it if dE <= 0; otherwise flip it only with probability exp(-dE / T). Cold lattices settle into large
// domains that all point one way; hot ones stay a random mess. One sweep is as many attempts as there are spins.
import { Prng, fmath, type TracedGrid, type TracedPlot, type Tracer } from '#algoviz';

/** The state a spin is drawn in: spin up or spin down. */
function state(spin: number): string {
  return spin === 1 ? 'frontier' : 'visited';
}

/** The sum of the four neighbouring spins; the lattice wraps round at the edges. */
function neighbourSum(spins: number[][], r: number, c: number): number {
  const n = spins.length;
  return spins[(r + n - 1) % n][c] + spins[r][(c + 1) % n] + spins[(r + 1) % n][c] + spins[r][(c + n - 1) % n];
}

/** -(sum of s_i * s_j over neighbouring pairs), each pair counted once: to the right and below. */
function energy(spins: number[][]): number {
  const n = spins.length;
  let total = 0;
  for (let r = 0; r < n; r++) {
    for (let c = 0; c < n; c++) {
      total += spins[r][c] * (spins[r][(c + 1) % n] + spins[(r + 1) % n][c]);
    }
  }
  return -total;
}

/** One Metropolis step. Returns the spin tried, the energy change of flipping it and whether it flipped. */
function attempt(spins: number[][], temperature: number, prng: Prng): [number, number, number, boolean] {
  const n = spins.length;
  const r = prng.nextInt(n);
  const c = prng.nextInt(n);
  const delta = 2 * spins[r][c] * neighbourSum(spins, r, c);
  const flip = delta <= 0 || prng.nextDouble() < fmath.exp(-delta / temperature);
  if (flip) {
    spins[r][c] = -spins[r][c];
  }
  return [r, c, delta, flip];
}

/** Run `sweeps` sweeps. The first `detailed` attempts are shown one by one; after that the lattice is
 * redrawn once at the end of every sweep. */
function metropolis(
  lattice: TracedGrid,
  chart: TracedPlot,
  t: Tracer,
  spins: number[][],
  temperature: number,
  sweeps: number,
  detailed: number,
  prng: Prng,
): void {
  const n = spins.length;
  let e = energy(spins);
  let m = 0;
  for (const row of spins) {
    for (const s of row) {
      m += s;
    }
  }
  const shown = spins.map((row) => [...row]); // the lattice as last drawn
  t.set('energy', e);
  t.set('magnetisation', m);
  chart.add('energy', 0, e / (n * n));
  chart.add('magnetisation', 0, m / (n * n));
  for (let sweep = 1; sweep <= sweeps; sweep++) {
    for (let k = 0; k < n * n; k++) {
      const step = (sweep - 1) * n * n + k;
      if (step === detailed) {
        t.note(`From here on the lattice is redrawn once per sweep of ${n * n} attempts.`);
      }
      if (step >= detailed) {
        t.pause();
      }
      const [r, c, delta, flip] = attempt(spins, temperature, prng);
      lattice.mark(r, c, 'active');
      if (flip) {
        e += delta;
        m += 2 * spins[r][c];
        t.set('energy', e);
      }
      lattice.mark(r, c, state(spins[r][c]));
      if (step < detailed) {
        shown[r][c] = spins[r][c];
      }
    }
    t.resume();
    for (let r = 0; r < n; r++) {
      for (let c = 0; c < n; c++) {
        if (shown[r][c] !== spins[r][c]) {
          shown[r][c] = spins[r][c];
          lattice.mark(r, c, state(spins[r][c]));
        }
      }
    }
    t.set('sweep', sweep);
    t.set('energy', e);
    t.set('magnetisation', m);
    chart.add('energy', sweep, e / (n * n));
    chart.add('magnetisation', sweep, m / (n * n));
  }
}

interface Input {
  size: number;
  temperature: number;
  start: string;
  sweeps: number;
  detailed: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('frontier', 'Spin up');
  t.legend('visited', 'Spin down');
  t.legend('active', 'Trying to flip');
  const n = input.size;
  const prng = new Prng(input.seed);
  const spins: number[][] = [];
  for (let r = 0; r < n; r++) {
    const row: number[] = [];
    for (let c = 0; c < n; c++) {
      row.push(input.start === 'random' ? 1 - 2 * prng.nextInt(2) : 1);
    }
    spins.push(row);
  }
  const lattice = t.grid('lattice', { cells: new Array<string>(n).fill('.'.repeat(n)) });
  for (let r = 0; r < n; r++) {
    for (let c = 0; c < n; c++) {
      lattice.mark(r, c, state(spins[r][c]));
    }
  }
  const chart = t.plot('measurements', ['energy', 'magnetisation'], 'sweep', 'per spin');
  t.set('T', input.temperature);
  metropolis(lattice, chart, t, spins, input.temperature, input.sweeps, input.detailed, prng);
}
