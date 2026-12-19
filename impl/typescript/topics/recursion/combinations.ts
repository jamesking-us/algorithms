// Combinations: every way to choose k of n values, by backtracking, skipping branches that cannot reach k.
import type { TracedArray, TracedStack, Tracer } from '#algoviz';

/** Return every k-element subset of the values, each in the order the values appear. */
export function combinations(a: TracedArray, t: Tracer, k: number): number[][] {
  const chosen = t.stack('chosen');
  const found: number[][] = [];
  choose(a, t, chosen, k, 0, [], found);
  a.range('candidates', 0, -1);
  return found;
}

/** The values in `picked` are chosen. Choose the rest from positions start and later. */
function choose(
  a: TracedArray,
  t: Tracer,
  chosen: TracedStack<number>,
  k: number,
  start: number,
  picked: number[],
  found: number[][],
): void {
  const need = k - picked.length;
  t.enter('choose', { start, need });
  if (need === 0) {
    found.push([...picked]); // k values chosen: one combination
    t.set('combinations', found.length);
    t.set('latest', picked.map((value) => String(value)).join(', '));
    t.exit();
    return;
  }
  const n = a.size();
  a.range('candidates', start, n - 1);
  for (let i = start; i < n; i++) {
    if (n - i < need) {
      // Prune: fewer values are left than are still needed, so no choice from here can succeed.
      a.range('too few left', i, n - 1);
      a.range('too few left', 0, -1);
      break;
    }
    const value = a.get(i);
    picked.push(value);
    chosen.push(value);
    a.mark(i, 'path');
    choose(a, t, chosen, k, i + 1, picked, found);
    a.range('candidates', start, n - 1);
    picked.pop(); // undo the choice, so the next value takes its place
    chosen.pop();
    a.mark(i, 'idle');
  }
  t.exit();
}

export function run(input: { values: number[]; k: number }, t: Tracer): void {
  const a = t.array('values', input.values);
  t.legend('path', 'Chosen');
  combinations(a, t, input.k);
}
