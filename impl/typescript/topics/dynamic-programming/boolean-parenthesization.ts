// Boolean parenthesization: in how many ways can brackets be put into T|F&T^F so that it comes out true?
//
// Two tables over the stretches of the expression: the ways each stretch can be true, and false.
import type { TracedText, Tracer } from '#algoviz';

/** `expression` alternates operands (T, F) and operators (& | ^), starting and ending with an operand. */
export function countTrue(expression: TracedText, t: Tracer): number {
  const n = Math.floor((expression.size() + 1) / 2); // operand k is at position 2k, the operator after it at 2k + 1
  const names: string[] = [];
  for (let k = 0; k < n; k++) {
    names.push(`${expression.peek(2 * k)}${k + 1}`);
  }
  const whenTrue = t.table('true', names, names); // true[i][j]: the ways operands i..j can be bracketed to give T
  const whenFalse = t.table('false', names, names); // false[i][j]: the same for F

  for (let i = 0; i < n; i++) {
    if (expression.get(2 * i) === 'T') {
      whenTrue.set(i, i, 1);
      whenFalse.set(i, i, 0);
    } else {
      whenTrue.set(i, i, 0);
      whenFalse.set(i, i, 1);
    }
  }

  for (let length = 2; length <= n; length++) {
    for (let i = 0; i < n - length + 1; i++) {
      const j = i + length - 1;
      expression.range('stretch', 2 * i, 2 * j);
      let waysTrue = 0;
      let waysFalse = 0;
      for (let k = i; k < j; k++) {
        // The operator after operand k is applied last: to i..k on its left and k+1..j on its right.
        const op = expression.get(2 * k + 1);
        const leftTrue = whenTrue.get(i, k);
        const leftFalse = whenFalse.get(i, k);
        const rightTrue = whenTrue.get(k + 1, j);
        const rightFalse = whenFalse.get(k + 1, j);
        const both = (leftTrue + leftFalse) * (rightTrue + rightFalse); // every pairing of the two sides
        if (op === '&') {
          waysTrue += leftTrue * rightTrue;
          waysFalse += both - leftTrue * rightTrue;
        } else if (op === '|') {
          waysTrue += both - leftFalse * rightFalse;
          waysFalse += leftFalse * rightFalse;
        } else { // "^"
          waysTrue += leftTrue * rightFalse + leftFalse * rightTrue;
          waysFalse += leftTrue * rightTrue + leftFalse * rightFalse;
        }
      }
      whenTrue.set(i, j, waysTrue);
      whenFalse.set(i, j, waysFalse);
    }
  }
  expression.range('stretch', 1, 0);
  whenTrue.mark(0, n - 1, 'done');
  t.set('ways to get true', whenTrue.value(0, n - 1));
  return whenTrue.value(0, n - 1);
}

export function run(input: { expression: string }, t: Tracer): void {
  countTrue(t.text('expression', input.expression), t);
}
