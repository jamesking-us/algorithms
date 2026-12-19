// Monotonic stack: a stack whose values stay in order from bottom to top. One pass with it finds,
// for every position, the next greater value to its right, or the largest rectangle under a histogram.
import type { TracedArray, TracedStack, Tracer } from '#algoviz';

/**
 * Write into `answer` the first value to the right of each position that is greater than it,
 * or -1 if there is none.
 *
 * The stack holds the positions still waiting for their answer. Their values never increase from
 * the bottom to the top, so a new value that beats the top has found the answer for it, and may
 * go on to beat the positions below it too.
 */
export function nextGreater(values: TracedArray, answer: TracedArray, stack: TracedStack<number>): void {
  for (let i = 0; i < values.size(); i++) {
    values.pointer('i', i);
    while (!stack.empty() && values.less(stack.top(), i)) {
      const j = stack.pop();
      const value = values.get(i);
      answer.set(j, value);
      values.mark(j, 'done');
    }
    stack.push(i);
    values.mark(i, 'frontier');
  }
  values.pointer('i', -1);
  // Whatever is left on the stack has nothing greater to its right: its answer stays -1.
  while (!stack.empty()) {
    const j = stack.pop();
    values.mark(j, 'rejected');
  }
}

/**
 * The largest area of a rectangle that fits under the bars of a histogram, each one unit wide.
 *
 * The stack holds positions whose heights never decrease from the bottom to the top. When a
 * lower bar arrives at i, each taller bar popped is the shortest bar of a rectangle that spans
 * from just after the bar below it on the stack to just before i: that is as far as it reaches.
 */
export function largestRectangle(heights: TracedArray, stack: TracedStack<number>, t: Tracer): number {
  const n = heights.size();
  let best = 0;
  let bestLo = 0;
  let bestHi = -1;
  for (let i = 0; i < n + 1; i++) {
    heights.pointer('i', i < n ? i : -1);
    // Past the last bar comes an imaginary bar of height 0, lower than all of them.
    while (!stack.empty() && (i === n || heights.less(i, stack.top()))) {
      const top = stack.pop();
      const height = heights.get(top);
      const left = stack.empty() ? 0 : stack.top() + 1;
      const area = height * (i - left);
      heights.mark(top, 'done');
      heights.range('rectangle', left, i - 1);
      t.set('area', `${height} x ${i - left} = ${area}`);
      if (area > best) {
        best = area;
        bestLo = left;
        bestHi = i - 1;
        t.set('best', best);
      }
    }
    if (i < n) {
      stack.push(i);
      heights.mark(i, 'frontier');
    }
  }
  heights.range('rectangle', bestLo, bestHi);
  t.set('area', null);
  return best;
}

export function run(input: { problem: string; values: number[] }, t: Tracer): void {
  const values = input.values;
  if (input.problem === 'histogram') {
    t.legend('frontier', 'On the stack');
    t.legend('done', 'Measured');
    const heights = t.array('heights', values);
    const stack = t.stack('stack');
    t.set('best', 0);
    const best = largestRectangle(heights, stack, t);
    t.note(`The largest rectangle has area ${best}`);
  } else {
    t.legend('frontier', 'Waiting');
    t.legend('done', 'Answered');
    t.legend('rejected', 'Nothing greater');
    const array = t.array('values', values);
    const answer = t.array('next greater', new Array<number>(values.length).fill(-1));
    const stack = t.stack('stack');
    nextGreater(array, answer, stack);
  }
}
