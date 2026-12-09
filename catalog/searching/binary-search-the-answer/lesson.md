## The idea

Some questions ask for the smallest value that is good enough. Here: packages with the given
weights must be shipped **in order**, one day after another, and all within `days` days. What
is the smallest ship capacity that makes it?

Nobody hands us a sorted array to search, but the answers themselves are ordered. A ship of
capacity `c` either manages or it does not, and if `c` manages, every larger ship manages too.
So the capacities look like `no, no, …, no, yes, yes, …, yes`, and binary search finds the
first `yes`. Each probe asks one yes-or-no question, `ships_in_time(capacity)`, and answers it
by simulation.

On screen, the call stack shows the capacity being tried. Inside the call, the bracket marks
the packages loaded on the current `day`; when the next package does not fit, a new day starts
and the bracket jumps. The Variables panel shows `lo` and `hi`, the range of capacities still
in question.

## Why it works

Two facts make it work.

- **The check is correct.** For a fixed capacity, loading each day as full as it will go is
  never worse than stopping early: stopping early only pushes packages to later days.
- **The answers are monotone.** A plan that works with capacity `c` still works with a bigger
  ship, so once the answer is yes it stays yes.

The search keeps the statement **the answer lies in `lo .. hi`**. It starts true: `lo` is the
heaviest package, since no smaller ship can carry it, and `hi` is the total weight, which
always fits in one day. If `mid` works, the answer is `mid` or smaller, so `hi = mid`; if not,
nothing at or below `mid` works, so `lo = mid + 1`. When `lo == hi` that one value is the
answer.

## Cost

Each check reads every package once, and there are about `log₂(total − heaviest)` checks, so
the cost is `O(n log S)` where `S` is the total weight. Trying every capacity from `lo` upwards
would take up to `S` checks instead.

**Ten packages in five days** narrows 10 .. 55 down to 15 in five checks. **Everything in one
day** ends at the total weight, 44, and **A day for every package** ends at the heaviest
package, 9: the two ends of the range. In **One heavy package decides**, the 18 cannot share a
ship with anything, and the answer is 18. A check that fails can stop as soon as one day too
many is needed.

## Pitfalls

- **A question that is not monotone.** If a larger value can turn a yes back into a no, binary
  search returns nonsense. Check the monotonicity argument before writing the loop.
- **Mixing up "first yes" and "last no".** With `hi = mid` and `lo = mid + 1` the loop finds the
  first yes; the midpoint must round down, or the loop can stall with `lo = hi - 1`.
- **Bounds that are too tight.** `lo` must be a value that may be the answer and `hi` one that
  surely works. A `lo` below the heaviest package makes the check meaningless.
- **Overflow.** The total of many large weights can overflow a 32-bit integer.

## In practice

This is how many optimisation problems are solved in practice and in programming contests:
the smallest time to finish all jobs on `k` machines, splitting an array into `k` parts with the
smallest largest sum, placing routers as far apart as possible, the largest square that fits.
Whenever "can it be done with `x`?" is easy and monotone in `x`, search on `x`. Python's
`bisect` functions accept a `key` since 3.10, and C++'s `std::partition_point` finds the first
`yes` in any partitioned range; both can drive such a search without an explicit loop. For
real-valued answers, bisection on a fixed number of iterations does the same job.
