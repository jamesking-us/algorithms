// Gaussian elimination: solve a system of linear equations by clearing one column at a time, in whole numbers.
import type { GridSpec, TracedGrid, Tracer } from '#algoviz';

/** Exchange two equations. The system keeps the same solutions. */
function swapRows(m: TracedGrid, a: number, b: number): void {
  for (let j = 0; j < m.cols(); j++) {
    const upper = m.value(a, j);
    const lower = m.value(b, j);
    m.set(a, j, lower);
    m.set(b, j, upper);
  }
}

/** The fraction in lowest terms, such as -3/2, or as a whole number when the denominator is 1. */
function fractionText(numerator: number, denominator: number): string {
  let a = Math.abs(numerator);
  let b = Math.abs(denominator);
  while (b !== 0) {
    [a, b] = [b, a % b];
  }
  const sign = (numerator < 0) !== (denominator < 0) ? -1 : 1;
  const top = sign * Math.floor(Math.abs(numerator) / a);
  const bottom = Math.floor(Math.abs(denominator) / a);
  return bottom === 1 ? String(top) : `${top}/${bottom}`;
}

/**
 * Solve n equations in n unknowns. Row i of m holds the coefficients of equation i, then its right-hand side.
 *
 * Return the unknowns as fractions in lowest terms, or null if the equations do not have exactly one
 * solution. Every step stays in whole numbers (Bareiss's form of elimination), so nothing is rounded.
 */
function solve(m: TracedGrid, names: string[], t: Tracer): string[] | null {
  const n = m.rows();
  let previous = 1; // the pivot of the step before; every entry a step computes is divisible by it
  for (let k = 0; k < n; k++) {
    // Partial pivoting: of the entries in column k on or below the diagonal, take the largest in size.
    let pivotRow = k;
    let largest = Math.abs(m.get(k, k));
    for (let i = k + 1; i < n; i++) {
      const size = Math.abs(m.get(i, k));
      if (size > largest) {
        pivotRow = i;
        largest = size;
      }
    }
    if (largest === 0) {
      for (let i = k; i < n; i++) {
        m.mark(i, k, 'rejected');
      }
      t.note(`No equation is left to fix ${names[k]}: the system does not have exactly one solution`);
      return null;
    }
    if (pivotRow !== k) {
      t.note(`Swap rows ${k + 1} and ${pivotRow + 1} to bring ${m.value(pivotRow, k)} onto the diagonal`);
      swapRows(m, k, pivotRow);
    }
    m.mark(k, k, 'pivot');
    const pivot = m.value(k, k);

    // Clear column k below the pivot: pivot times the row, minus the row's own entry times the pivot row.
    for (let i = k + 1; i < n; i++) {
      const factor = m.get(i, k);
      for (let j = k + 1; j <= n; j++) {
        const above = m.get(k, j);
        const here = m.get(i, j);
        m.set(i, j, Math.floor((pivot * here - factor * above) / previous)); // the division leaves no remainder
      }
      m.set(i, k, 0);
    }
    previous = pivot;
  }

  // Back-substitution, last equation first. The last pivot is a common denominator for every unknown.
  const common = m.value(n - 1, n - 1);
  const numerators: number[] = new Array<number>(n).fill(0); // unknown i is numerators[i] / common
  const solution: string[] = new Array<string>(n).fill('');
  for (let i = n - 1; i >= 0; i--) {
    let total = common * m.get(i, n);
    for (let j = i + 1; j < n; j++) {
      total -= m.get(i, j) * numerators[j]; // move the unknowns already found to the right-hand side
    }
    numerators[i] = Math.floor(total / m.get(i, i)); // again without remainder
    m.mark(i, i, 'done');
    solution[i] = fractionText(numerators[i], common);
    t.set(names[i], solution[i]);
  }
  return solution;
}

interface Input {
  system: GridSpec & { col_labels: string[] };
}

export function run(input: Input, t: Tracer): void {
  const m = t.grid('matrix', input.system);
  solve(m, input.system.col_labels, t);
}
