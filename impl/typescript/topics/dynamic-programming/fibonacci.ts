// Fibonacci three ways: plain recursion, recursion with a memo, and a table filled bottom-up.
import type { TracedArray, Tracer } from '#algoviz';

const UNKNOWN = -1; // a memo slot whose answer has not been computed yet

/** Follow the definition directly. Nothing is remembered, so subproblems are solved repeatedly. */
function fibNaive(n: number, calls: TracedArray, t: Tracer): number {
  t.enter('fib', { n });
  calls.set(n, calls.toArray()[n] + 1); // tally how often each subproblem is solved
  let result: number;
  if (n < 2) {
    result = n;
  } else {
    const a = fibNaive(n - 1, calls, t);
    const b = fibNaive(n - 2, calls, t);
    result = a + b;
  }
  t.exit();
  return result;
}

/** The same recursion, but each answer is written in the memo and looked up from then on. */
function fibMemo(n: number, memo: TracedArray, t: Tracer): number {
  t.enter('fib_memo', { n });
  let result = memo.get(n);
  if (result === UNKNOWN) {
    if (n < 2) {
      result = n;
    } else {
      const a = fibMemo(n - 1, memo, t);
      const b = fibMemo(n - 2, memo, t);
      result = a + b;
    }
    memo.set(n, result);
  }
  t.exit();
  return result;
}

/** No recursion: fill the table from the smallest subproblems upwards. */
function fibTable(n: number, t: Tracer): number {
  const table = t.array('table', new Array<number>(n + 1).fill(0));
  table.set(0, 0);
  if (n >= 1) {
    table.set(1, 1);
  }
  for (let i = 2; i <= n; i++) {
    const a = table.get(i - 1);
    const b = table.get(i - 2);
    table.set(i, a + b);
  }
  const answer = table.get(n);
  table.mark(n, 'path');
  return answer;
}

export function run(input: { n: number }, t: Tracer): void {
  const n = input.n;
  const calls = t.array('calls', new Array<number>(n + 1).fill(0));
  fibNaive(n, calls, t);
  t.note('Plain recursion is done. Next: the same recursion, but every answer is kept in a memo.');
  const memo = t.array('memo', new Array<number>(n + 1).fill(UNKNOWN));
  fibMemo(n, memo, t);
  t.note('Last: no recursion at all. Fill a table from the smallest subproblem up.');
  const answer = fibTable(n, t);
  t.set('answer', answer);
}
