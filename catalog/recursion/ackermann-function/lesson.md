## The idea

The Ackermann function takes two natural numbers and is defined by three lines:

- `A(0, n) = n + 1`
- `A(m, 0) = A(m − 1, 1)`
- `A(m, n) = A(m − 1, A(m, n − 1))`

The code is exactly these three lines. What makes it interesting is the third one: before the
outer call `A(m − 1, …)` can start, the inner call `A(m, n − 1)` must finish and produce its
argument. Each frame is waiting for a result that it will immediately feed into another call.

Watch the call stack in **A(2, 2) = 7**. It climbs, falls back a little, climbs higher. The
`calls` counter reaches 27, and the **depth** chart plots how many frames were on the stack
when each call began: a saw-tooth whose teeth keep getting taller, up to 8 frames. The
**values** table has a row for each `m` and a column for each `n`; every time a call returns,
its result is written into its cell. Many cells are written more than once: the 27 calls
compute only 15 different values.

## Why it works

The function is total: every call returns. The argument for that is a nested induction.
Order the pairs `(m, n)` lexicographically: `(m', n')` is smaller than `(m, n)` if `m' < m`, or
if `m' = m` and `n' < n`. Every recursive call is on a smaller pair. `A(m − 1, 1)` and
`A(m − 1, anything)` lower `m`; `A(m, n − 1)` keeps `m` and lowers `n`. There is no infinite
descending chain of such pairs, so the recursion bottoms out, even though the second argument
of an outer call can be enormous.

Each row grows from the one below it. Row 1 adds two (`A(1, n) = n + 2`), row 2 doubles
(`A(2, n) = 2n + 3`), row 3 raises 2 to a power (`A(3, n) = 2ⁿ⁺³ − 3`), and row 4 stacks powers
of 2 into a tower. Every primitive recursive function, which is anything computable with
`for` loops whose bounds are fixed before the loop starts, is eventually outgrown by some row.
The diagonal `A(n, n)` outgrows all of them, so Ackermann's function is computable but not
primitive recursive. It needs either unbounded recursion or a `while` loop with an explicit
stack.

## Cost

The number of calls is far larger than the answer. **A(1, 3) = 5** takes 8 calls and the stack
just walks down and up once. **A(2, 3) = 9** takes 44 calls, 10 frames deep. **A(3, 1) = 13**
takes 106 calls and reaches 15 frames. `A(3, 2)` takes 541 calls. `A(4, 1) = 65,533` takes
2,862,984,010 calls with a stack about 65,000 frames deep, and `A(4, 2)` has 19,729 decimal
digits: no computer will ever evaluate it by this definition.

The stack depth is roughly the value being computed: computing `A(1, x)` descends through
`A(1, x − 1)`, `A(1, x − 2)` and so on, one frame per step, and `x` gets nearly as large as the
answer.

## Pitfalls

- **Stack overflow.** Even `A(4, 1)` needs some 65,000 nested frames, far beyond Python's
  default limit of 1,000 and enough to overflow a small thread stack anywhere. Converting the
  recursion to a loop with an explicit stack of pending `m` values removes the limit but not
  the time.
- **Memoising helps less than it seems.** The table shows the repeated cells, but the inner
  argument keeps growing, so most cells are new. Using the closed forms for small `m` is what
  makes `A(4, n)` reachable at all.
- **Overflow of the answer.** `A(4, 2)` does not fit in any fixed-width integer.
- **Several definitions.** Ackermann's original had three arguments; the two-argument version
  shown here is Rózsa Péter's and Raphael Robinson's. Variants differ by small constants.

## In practice

Nobody computes Ackermann values. The function matters as a counterexample in computability
theory, as a benchmark of how well a language implementation handles deep recursion, and
through its inverse. The inverse Ackermann function `α(n)` grows so slowly that it is at most
4 for any input that fits in the universe, and it is the amortized cost per operation of a
union-find structure with union by rank and path compression.
