## The idea

Each Fibonacci number is the sum of the two before it: `fib(n) = fib(n-1) + fib(n-2)`, starting
from `fib(0) = 0` and `fib(1) = 1`. Written as a recursive function, the definition works, but
it is wasteful: `fib(n-1)` works out `fib(n-2)` all over again, both of them work out
`fib(n-3)`, and so on down.

The run computes the same number three ways, one after the other.

1. **Plain recursion.** Watch the call stack, and the top row of bars, `calls`, which counts
   how many times each `fib(k)` has been called. The bars for small `k` keep growing: the
   same questions are being answered over and over.
2. **Memoization.** The same recursion with a notebook, the middle row, `memo`. A slot that
   holds `-1` has no answer yet. Every call looks in the memo first. Only if the slot is
   empty does it work the value out, and it writes the answer down before returning.
3. **Tabulation.** No recursion at all. The bottom row, `table`, is filled from left to
   right, each entry from the two on its left.

Memoization and tabulation are the two forms of **dynamic programming**: solve each
subproblem once and keep the answer.

## Why it works

Two properties of the problem make this possible. They are the two to look for in any
problem.

- **Overlapping subproblems.** The recursion only ever asks for `n + 1` different values,
  `fib(0)` to `fib(n)`, but it asks for them an exponential number of times. Storing `n + 1`
  answers removes all the repetition.
- **A fixed order of dependence.** `fib(k)` depends only on smaller `k`. Memoization finds
  the order by recursing: the first call for each `k` computes it, and every later call is a
  lookup. Tabulation uses the order directly: when the loop reaches `k`, entries `k - 1` and
  `k - 2` are already filled in.

Both use the same recurrence and compute the same values. They differ in who decides the
order: the recursion, or the loop.

## Cost

| Method | Work | Extra space |
|---|---|---|
| Plain recursion | `2·fib(n+1) − 1` calls, growing about 1.6 times per step of `n` | `O(n)` call stack |
| Memoization | `2n − 1` calls, for `n ≥ 1` | `O(n)` memo, `O(n)` call stack |
| Tabulation | `n − 1` additions | `O(n)` table |

Compare the three inputs. Plain recursion makes 9 calls for `n = 4`, 25 for `n = 6` and 67
for `n = 8`. The memoized version makes 7, 11 and 15. The Calls counter under the stage
adds the two together.

If only the final number is wanted, the last two entries are enough and the table shrinks to
two variables.

## Pitfalls

- **Deep recursion.** Memoization still recurses `n` levels deep before the first answer
  comes back. For large `n` that overflows the call stack. Tabulation has no such limit.
- **The "empty" marker must not be a possible answer.** `-1` works because no Fibonacci
  number is negative. Marking empty slots with `0` would make `fib(0)` look as if it had
  never been computed.
- **Overflow.** `fib(47)` does not fit in a signed 32-bit integer, and `fib(93)` does not
  fit in a signed 64-bit one.

## In practice

Nobody needs dynamic programming to compute Fibonacci numbers: a loop with two variables
does it, and the fast-doubling identities do it in `O(log n)` steps. The example matters
because it is the smallest problem that shows the whole pattern.

Memoization is the quick way to speed up a recursive function that already exists. Python's
`functools.cache` does it in one line. Tabulation is the better choice when the order of the
subproblems is known, when the recursion would be too deep, or when only the last few
entries need to be kept.
