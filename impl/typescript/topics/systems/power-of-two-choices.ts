// The power of two choices: balls (requests) are placed in bins (servers) one at a time. Placing each
// ball in a random bin leaves some bins far fuller than average. Looking at two random bins and taking
// the less loaded one brings the fullest bin down to near the average, almost as well as always taking
// the least loaded bin of all, which needs to know every load. When the loads a dispatcher sees are
// stale, refreshed only every few balls, "least loaded" sends a whole batch to the same bin, while two
// random choices spread it.
import { Prng, type TracedArray, type Tracer } from '#algoviz';

const STRATEGIES = ['random', 'two choices', 'least loaded'];

/** The bin with the smallest load; the first such bin on a tie. */
function least(loads: number[]): number {
  let best = 0;
  for (let b = 1; b < loads.length; b++) {
    if (loads[b] < loads[best]) {
      best = b;
    }
  }
  return best;
}

interface Input {
  bins: number;
  balls: number;
  stale: number;
  seed: number;
}

/** Place the balls by all three strategies at once. Returns each strategy's final loads. */
export function balance(input: Input, t: Tracer): number[][] {
  const bins = input.bins;
  const balls = input.balls;
  const stale = input.stale; // loads are seen as they were at the last refresh, every `stale` balls; 1 is fresh
  const prng = new Prng(input.seed);
  t.legend('target', 'Fullest bin');
  const labels = Array.from({ length: bins }, (_, b) => String(b));
  const arrays: TracedArray[] = STRATEGIES.map((name) => t.labelledArray(name, new Array<number>(bins).fill(0), labels));
  const chart = t.plot('fullest bin', STRATEGIES, 'balls placed', 'balls in the fullest bin', { steps: STRATEGIES });
  chart.reference('average at the end', balls / bins);
  const loads = STRATEGIES.map(() => new Array<number>(bins).fill(0));
  const seen = STRATEGIES.map(() => new Array<number>(bins).fill(0)); // the loads as the dispatcher last saw them
  const fullest = [0, 0, 0];
  const top = [-1, -1, -1]; // a bin holding that many, marked
  for (const name of STRATEGIES) {
    chart.add(name, 0, 0);
  }
  for (let ball = 0; ball < balls; ball++) {
    if (ball % stale === 0) {
      if (ball === stale && stale > 1) {
        t.note(
          `The loads are refreshed. Until now least loaded sent every ball to bin ${least(seen[2])}: ` +
            `on loads up to ${stale} balls old it looked the emptiest every time`,
        );
      }
      for (let s = 0; s < STRATEGIES.length; s++) {
        seen[s] = [...loads[s]];
      }
    }
    const first = prng.nextInt(bins);
    let second = prng.nextInt(bins - 1);
    if (second >= first) {
      second++; // two different bins
    }
    arrays[1].pointer('first', first);
    arrays[1].pointer('second', second);
    const other = prng.nextInt(bins);
    const chosen = [other, seen[1][first] <= seen[1][second] ? first : second, least(seen[2])];
    for (let s = 0; s < STRATEGIES.length; s++) {
      const b = chosen[s];
      loads[s][b]++;
      arrays[s].set(b, loads[s][b]);
      if (loads[s][b] > fullest[s]) {
        fullest[s] = loads[s][b];
        chart.add(STRATEGIES[s], ball + 1, fullest[s]);
        if (top[s] !== b) {
          if (top[s] >= 0) {
            arrays[s].mark(top[s], 'idle');
          }
          arrays[s].mark(b, 'target');
          top[s] = b;
        }
      }
    }
  }
  arrays[1].pointer('first', -1);
  arrays[1].pointer('second', -1);
  STRATEGIES.forEach((name, s) => chart.add(name, balls, fullest[s]));
  t.note(
    `${balls} balls in ${bins} bins. Fullest bin: random ${fullest[0]}, two choices ${fullest[1]}, ` +
      `least loaded ${fullest[2]}`,
  );
  return loads;
}

export function run(input: Input, t: Tracer): void {
  balance(input, t);
}
