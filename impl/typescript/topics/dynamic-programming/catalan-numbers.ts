// Catalan numbers: count the ways to write n matching pairs of brackets, from the counts for fewer pairs.
import type { Tracer } from '#algoviz';

/**
 * Every sequence of matching brackets with this many pairs, written as "(" inside ")" after.
 *
 * They come grouped by how many pairs the first bracket encloses, as in the recurrence.
 */
function bracketSequences(pairs: number): string[] {
  if (pairs === 0) {
    return [''];
  }
  const found: string[] = [];
  for (let inside = 0; inside < pairs; inside++) {
    for (const a of bracketSequences(inside)) {
      for (const b of bracketSequences(pairs - 1 - inside)) {
        found.push('(' + a + ')' + b);
      }
    }
  }
  return found;
}

/** Return C(n), the number of sequences of n matching bracket pairs, and list the sequences of `listed` pairs. */
export function catalan(n: number, listed: number, t: Tracer): number {
  const counts: string[] = [];
  for (let m = 0; m <= n; m++) {
    counts.push(String(m));
  }
  const numbers = t.table('catalan', ['C'], counts); // catalan[m]: C(m)
  const pairLabels: string[] = [];
  for (let m = 1; m <= n; m++) {
    pairLabels.push(m === 1 ? '1 pair' : `${m} pairs`);
  }
  const insides: string[] = [];
  for (let i = 0; i < n; i++) {
    insides.push(String(i));
  }
  const terms = t.table('terms', pairLabels, insides);
  // terms[m - 1][i]: the sequences of m pairs whose first bracket encloses i pairs, C(i) * C(m - 1 - i)
  numbers.set(0, 0, 1); // one sequence with no brackets: the empty one

  for (let m = 1; m <= n; m++) {
    let total = 0;
    for (let i = 0; i < m; i++) {
      const inside = numbers.get(0, i); // what the first bracket encloses
      const after = numbers.get(0, m - 1 - i); // what follows it
      terms.set(m - 1, i, inside * after);
      total += inside * after;
    }
    numbers.set(0, m, total);
  }
  t.set(`C(${n})`, numbers.value(0, n));

  // Write out the sequences of `listed` pairs, one group of the recurrence at a time.
  for (let pairsInside = 0; pairsInside < listed; pairsInside++) {
    const pairsAfter = listed - 1 - pairsInside;
    const group = t.text(`(${pairsInside})${pairsAfter}`, ''); // named after its shape: ( inside ) after
    terms.mark(listed - 1, pairsInside, 'active');
    for (const a of bracketSequences(pairsInside)) {
      for (const b of bracketSequences(pairsAfter)) {
        const separator = group.size() === 0 ? '' : ' ';
        group.append(separator + '(' + a + ')' + b);
      }
    }
    terms.mark(listed - 1, pairsInside, 'done');
  }
  return numbers.value(0, n);
}

export function run(input: { n: number; list: number }, t: Tracer): void {
  catalan(input.n, input.list, t);
}
