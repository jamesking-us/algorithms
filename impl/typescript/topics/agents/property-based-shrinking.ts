// Property-based testing and shrinking: instead of hand-picked examples, state a property that must
// hold for every input, generate random inputs until one breaks it, then shrink that input: try smaller
// variants (drop an element, halve a number) and keep any that still fails, until no variant does. What is
// left is a small counterexample that shows the bug with nothing else in the way.
import { Prng, type TracedGrid, type Tracer } from '#algoviz';

/** Meant to return the largest element. The loop stops one short, so it never looks at the last. */
function largestSkippingLast(xs: number[]): number {
  let best = xs[0];
  for (let i = 1; i < xs.length - 1; i++) {
    best = Math.max(best, xs[i]);
  }
  return best;
}

/** Meant to return the sum. It copies the list into a buffer with room for three numbers first, so
 * anything after the third is left out. */
function sumOfFirstThree(xs: number[]): number {
  const buffer = xs.slice(0, 3);
  let total = 0;
  for (const x of buffer) {
    total += x;
  }
  return total;
}

/** Meant to sort. It builds the answer by inserting each new value in place, and skips a value it
 * has already placed, so repeated values are lost. */
function sortDroppingRepeats(xs: number[]): number[] {
  const out: number[] = [];
  for (const x of xs) {
    let at = 0;
    while (at < out.length && out[at] < x) {
      at += 1;
    }
    if (at === out.length || out[at] !== x) {
      out.splice(at, 0, x);
    }
  }
  return out;
}

/** The property of each function under test. True if it holds for this input. */
function holds(fn: string, xs: number[]): boolean {
  if (fn === 'largest') {
    const result = largestSkippingLast(xs);
    return xs.every((x) => result >= x); // the largest is at least every element
  }
  if (fn === 'sum') {
    return sumOfFirstThree(xs) === sumOfFirstThree([...xs].reverse()); // a sum does not depend on the order
  }
  return sortDroppingRepeats(xs).length === xs.length; // sorting keeps every element
}

/** A list written as Python writes it: [3, 1, 2]. */
function show(xs: number[]): string {
  return `[${xs.join(', ')}]`;
}

class Search {
  readonly fn: string;
  readonly t: Tracer;
  readonly table: TracedGrid;
  readonly verdict: number; // the column that says whether the property held
  tried = 0;
  lastFailing = -1; // the row of the latest candidate that failed

  constructor(fn: string, width: number, t: Tracer) {
    this.fn = fn;
    this.t = t;
    this.table = t.table('candidates', [], [...Array.from({ length: width }, (_, c) => String(c)), 'holds?']);
    this.verdict = width;
  }

  /** Run the property on a candidate and add it to the table. Return true if the property FAILS. */
  fails(label: string, xs: number[]): boolean {
    this.tried += 1;
    const row = this.table.addRow(label);
    xs.forEach((x, c) => this.table.set(row, c, x));
    const ok = holds(this.fn, xs);
    this.table.setText(row, this.verdict, ok ? 'yes' : 'no');
    this.table.mark(row, this.verdict, ok ? 'visited' : 'target');
    if (!ok) {
      this.lastFailing = row;
    }
    return !ok;
  }

  /** Try random lists until one breaks the property. Return it, or null if `tests` lists all pass. */
  generate(tests: number, maxLength: number, maxValue: number, prng: Prng): number[] | null {
    for (let test = 1; test <= tests; test++) {
      const length = 1 + prng.nextInt(maxLength);
      const xs: number[] = [];
      for (let k = 0; k < length; k++) {
        xs.push(prng.nextInt(maxValue + 1));
      }
      if (this.fails(`test ${test}`, xs)) {
        return xs;
      }
    }
    return null;
  }

  /** Make a failing input smaller, one accepted step at a time, until no step keeps it failing. */
  shrink(start: number[]): number[] {
    let xs = start;
    let step = 0;
    let improved = true;
    while (improved) {
      improved = false;
      let i = 0;
      while (i < xs.length && xs.length > 1) {
        // first try leaving each element out
        step += 1;
        const candidate = [...xs.slice(0, i), ...xs.slice(i + 1)];
        if (this.fails(`drop ${step}`, candidate)) {
          xs = candidate;
          improved = true;
          this.t.set('smallest failing', show(xs));
        } else {
          i += 1;
        }
      }
      for (let j = 0; j < xs.length; j++) {
        // then try halving each number, for as long as that keeps failing
        while (xs[j] > 0) {
          step += 1;
          const candidate = [...xs.slice(0, j), Math.floor(xs[j] / 2), ...xs.slice(j + 1)];
          if (!this.fails(`halve ${step}`, candidate)) {
            break;
          }
          xs = candidate;
          improved = true;
          this.t.set('smallest failing', show(xs));
        }
      }
    }
    return xs;
  }
}

interface Input {
  function: string;
  max_length: number;
  tests: number;
  max_value: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('target', 'Fails: kept');
  t.legend('visited', 'Holds: discarded');
  t.legend('done', 'Smallest found');
  const search = new Search(input.function, input.max_length, t);
  const failing = search.generate(input.tests, input.max_length, input.max_value, new Prng(input.seed));
  if (failing === null) {
    t.note(
      `All ${input.tests} random lists satisfy the property. That is no proof: ` +
        'the generator may never produce the input that breaks it',
    );
    return;
  }
  t.set('smallest failing', show(failing));
  t.note(`Test ${search.tried} breaks the property with ${show(failing)}. Now shrink it: keep any smaller list that still fails`);
  const smallest = search.shrink(failing);
  search.table.mark(search.lastFailing, search.verdict, 'done');
  t.note(
    `No smaller variant of ${show(smallest)} fails: it is the counterexample to report, ` +
      `after ${search.tried} lists tried`,
  );
}
