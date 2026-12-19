// Linear sieve (Euler's sieve): find every prime up to n, crossing out each composite exactly once.
//
// Every composite c is p·i for exactly one pair in which p is the smallest prime factor of c. The sieve
// visits each i in turn and crosses out p·i for the primes p found so far, stopping at the first p that
// divides i: beyond it, p·i would have a smaller prime factor than p, and some other i will cross it out.
// Each number's smallest prime factor is recorded on the way.
import type { TracedArray, TracedGrid, Tracer } from '#algoviz';

/**
 * Return the primes up to n. Both tables show 1..n in reading order, with 1 left blank; factors
 * receives the smallest prime factor of every number, and primes fills from the left.
 */
function linearSieve(numbers: TracedGrid, factors: TracedGrid, primes: TracedArray, t: Tracer, n: number): number[] {
  const smallest = new Array<number>(n + 1).fill(0); // 0: not crossed out yet
  let found = 0;
  let crossings = 0;
  for (let i = 2; i <= n; i++) {
    if (smallest[i] === 0) { // nothing crossed i out: it is prime
      smallest[i] = i;
      numbers.markCell(i - 1, 'done');
      factors.setCell(i - 1, i);
      primes.set(found, i);
      found++;
    }
    numbers.markCell(i - 1, 'active');
    let stoppedAt = -1;
    for (let k = 0; k < found; k++) {
      const p = primes.get(k);
      if (p * i > n) {
        break; // every later product is larger still
      }
      smallest[p * i] = p; // p is no larger than the smallest prime factor of i, so it is that of p·i
      crossings++;
      numbers.markCell(p * i - 1, 'rejected');
      factors.setCell(p * i - 1, p);
      if (i % p === 0) {
        stoppedAt = k;
        primes.mark(k, 'pivot');
        break; // a larger prime q would give q·i, whose smallest factor is p, not q
      }
    }
    if (stoppedAt >= 0) {
      primes.mark(stoppedAt, 'idle');
    }
    numbers.markCell(i - 1, smallest[i] === i ? 'done' : 'rejected');
  }
  t.note(`${found} primes, and ${crossings} crossings for the ${n - 1 - found} composites: each crossed out once`);
  const result: number[] = [];
  for (let k = 0; k < found; k++) {
    result.push(primes.peek(k));
  }
  return result;
}

/** For comparison: run the sieve of Eratosthenes, counting in times how often each number is crossed out. */
function eratosthenesCrossings(times: TracedGrid, t: Tracer, n: number): number {
  const crossed = new Array<number>(n + 1).fill(0);
  let total = 0;
  for (let p = 2; p <= n; p++) {
    if (crossed[p] > 0) {
      continue;
    }
    t.set('p', p);
    for (let multiple = p * p; multiple <= n; multiple += p) { // every prime crosses out all its multiples
      crossed[multiple]++;
      total++;
      times.setCell(multiple - 1, crossed[multiple]);
      if (crossed[multiple] > 1) {
        times.markCell(multiple - 1, 'frontier'); // crossed out again
      }
    }
  }
  t.note(`Eratosthenes crosses out ${total} times: numbers with several prime factors are hit once by each`);
  return total;
}

/** How many primes there are up to n, so that the primes array has a slot for each. */
function primeCount(n: number): number {
  const composite = new Array<boolean>(n + 1).fill(false);
  let count = 0;
  for (let i = 2; i <= n; i++) {
    if (!composite[i]) {
      count++;
      for (let multiple = i * i; multiple <= n; multiple += i) {
        composite[multiple] = true;
      }
    }
  }
  return count;
}

/** 1..n in rows of the given width, with 1 left blank. */
function layout(n: number, columns: number): (number | null)[][] {
  const rows: (number | null)[][] = [];
  for (let start = 1; start <= n; start += columns) {
    const row: (number | null)[] = [];
    for (let value = start; value < Math.min(start + columns, n + 1); value++) {
      row.push(value > 1 ? value : null);
    }
    for (let k = 0; k < Math.max(0, start + columns - n - 1); k++) {
      row.push(null);
    }
    rows.push(row);
  }
  return rows;
}

interface Input {
  n: number;
  columns: number;
  compare?: boolean;
}

export function run(input: Input, t: Tracer): void {
  t.legend('pivot', 'Divides i');
  const n = input.n;
  const columns = input.columns;
  const numbers = t.grid('numbers', { values: layout(n, columns) });
  const rowLabels: string[] = [];
  for (let r = 0; r < Math.floor((n + columns - 1) / columns); r++) {
    rowLabels.push(String(r * columns));
  }
  const colLabels: string[] = [];
  for (let c = 0; c < columns; c++) {
    colLabels.push(String(c + 1)); // the number in a cell is its row label plus its column label
  }
  const factors = t.table('smallest factor', rowLabels, colLabels);
  const primes = t.array('primes', new Array<number>(primeCount(n)).fill(0));
  primes.extent(0, primes.size());
  linearSieve(numbers, factors, primes, t, n);
  if (input.compare ?? false) {
    t.legend('frontier', 'Crossed again');
    const times = t.table('Eratosthenes crossings', rowLabels, colLabels);
    eratosthenesCrossings(times, t, n);
  }
}
