// Delta debugging (the ddmin algorithm): a long input makes a program fail, and most of it has nothing
// to do with the failure. Cut the input into chunks and test each chunk alone, then the input without each
// chunk; keep any smaller input that still fails and start again from it. When nothing can be dropped, cut
// finer, until no single element can be removed. The program is a stand-in: it fails when its input holds
// certain elements in a certain order.
import type { TracedGrid, Tracer } from '#algoviz';

/** Stand-in for running the program: it fails when the elements of `trigger` all occur in the
 * input, in that order, with anything in between. */
function fails(candidate: string[], trigger: string[]): boolean {
  let matched = 0;
  for (const element of candidate) {
    if (matched < trigger.length && element === trigger[matched]) {
      matched += 1;
    }
  }
  return matched === trigger.length;
}

function sameList(a: number[], b: number[]): boolean {
  return a.length === b.length && a.every((x, i) => x === b[i]);
}

class Reducer {
  elements: string[];
  trigger: string[];
  t: Tracer;
  table: TracedGrid;
  verdict: number; // the column that says whether the program failed
  tests = 0;
  passed: number[][] = []; // the inputs already seen to pass, which need no second run
  smallest = -1; // the row of the smallest failing input so far

  constructor(elements: string[], trigger: string[], t: Tracer) {
    this.elements = elements;
    this.trigger = trigger;
    this.t = t;
    this.table = t.table('tests', [], [...elements.map((_, i) => String(i + 1)), 'fails?']);
    this.verdict = elements.length;
  }

  /** Run the program on the elements numbered in `kept`, a part of the `current` input, and add
   * the test to the table. Return true if the program still fails. An input that has passed
   * before is not run again. */
  test(label: string, kept: number[], current: number[]): boolean {
    if (this.passed.some((p) => sameList(p, kept))) {
      return false;
    }
    const row = this.table.addRow(label);
    let at = 0;
    for (const i of current) {
      if (at < kept.length && kept[at] === i) {
        this.table.setText(row, i, this.elements[i]);
        at += 1;
      } else {
        this.table.mark(row, i, 'rejected');
      }
    }
    const failed = fails(kept.map((i) => this.elements[i]), this.trigger);
    this.tests += 1;
    this.t.set('tests run', this.tests);
    this.table.setText(row, this.verdict, failed ? 'yes' : 'no');
    this.table.mark(row, this.verdict, failed ? 'target' : 'visited');
    if (failed) {
      this.smallest = row;
      this.t.set('smallest failing', kept.length);
    } else {
      this.passed.push(kept);
    }
    return failed;
  }

  /** Reduce the input to elements that are all needed. Return their numbers; removing any one
   * of them makes the failure go away. */
  ddmin(): number[] {
    let current = [...this.elements.keys()];
    let pieces = 2; // how many chunks the input is cut into
    while (current.length >= 2) {
      const size = current.length;
      const chunks: number[][] = [];
      for (let k = 0; k < pieces; k++) {
        chunks.push(current.slice(Math.floor(k * size / pieces), Math.floor((k + 1) * size / pieces)));
      }
      let reduced = false;
      for (let k = 0; k < pieces; k++) { // does one chunk fail alone?
        if (this.test(`only ${k + 1} of ${pieces}`, chunks[k], current)) {
          current = chunks[k];
          pieces = 2;
          reduced = true;
          break;
        }
      }
      if (!reduced && pieces > 2) { // does the input fail without one chunk? (With two chunks that is the other chunk.)
        for (let k = 0; k < pieces; k++) {
          const rest = current.filter((i) => !chunks[k].includes(i));
          if (this.test(`drop ${k + 1} of ${pieces}`, rest, current)) {
            current = rest;
            pieces -= 1;
            reduced = true;
            break;
          }
        }
      }
      if (!reduced) {
        if (pieces >= current.length) {
          break; // every chunk is one element, and none can go
        }
        pieces = Math.min(2 * pieces, current.length);
      }
    }
    return current;
  }
}

export function run(input: { elements: string[]; trigger: string[] }, t: Tracer): void {
  t.legend('rejected', 'Left out of this test');
  t.legend('target', 'Still fails: keep this input');
  t.legend('visited', 'Passes: put it back');
  t.legend('done', 'Smallest failing input');
  const elements = input.elements;
  const reducer = new Reducer(elements, input.trigger, t);
  const everything = [...elements.keys()];
  if (!reducer.test('input', everything, everything)) {
    t.note('The program passes on this input: there is no failure to reduce');
    return;
  }
  const smallest = reducer.ddmin();
  for (const i of smallest) {
    reducer.table.mark(reducer.smallest, i, 'done');
  }
  reducer.table.mark(reducer.smallest, reducer.verdict, 'done');
  t.note(`Reduced from ${elements.length} elements to ${smallest.length}: the program passes if any one more is `
    + `removed. That took ${reducer.tests} tests`);
}
