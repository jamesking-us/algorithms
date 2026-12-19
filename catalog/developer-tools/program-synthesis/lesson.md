## The idea

**Program synthesis by example** turns a handful of input-output pairs into a program that
produces them. The user says "0 gives −1, 1 gives 1, 2 gives 7" and gets back an expression.
The simplest method that works is **bottom-up enumeration**:

1. Fix a small language. Here it is arithmetic expressions over the inputs, a few constants
   and the operators listed in the input (`+`, `-`, `*`).
2. Build every expression of size 1 (an input or a constant), then every expression of size
   3 (two of those joined by an operator), then size 5, and so on. Each new expression is
   made from two already built.
3. Run each candidate on the example inputs. Stop at the first whose outputs are the wanted
   ones. Because sizes are tried in order, it is a smallest program that fits.

Done naively this drowns: the number of expressions multiplies at every size. The remedy is
**observational equivalence**. As far as the examples can tell, `x * 1` and `x` are the same
program, since they give the same outputs. Whatever can be built on top of one can be built
on top of the other with the same result, so only the first of them is kept. The search then
grows with the number of distinct *behaviours*, not the number of expressions.

The table `bank` has a column per example. Its first row, `wanted`, holds the target
outputs; every kept expression adds a row with its own outputs, coloured "Matches" where it
agrees with the target. The variable `candidate` names the expression being judged and says
whether it was kept or which earlier expression it behaves like. The table `sizes` counts,
per size, how many candidates were tried and how many kept. Small sizes are shown one
candidate at a time; from then on only the counts are shown, though the same code runs. The
table `examples` compares wanted and produced outputs at the end, including examples that
were held back from the search.

The search on screen is real and complete for this language: every count is computed, and
the program found is run, not looked up. The language is the stand-in. It is far smaller
than the string or table languages that practical synthesisers search.

## Why it works

Pruning is safe because an expression is only ever used through its outputs. If `a` and `b`
agree on every example, then `a + c` and `b + c` do too, for any `c`; by induction, any
program containing `a` has a twin containing `b`. Dropping `a` therefore loses no behaviour,
and the first expression to produce the wanted outputs is still found at the smallest size
at which any does.

In **found** the target is 2x² − 1 on x = 0, 1, 2. Size 1 gives `x` and `1`. At size 3,
twelve candidates are built and five dropped, among them `x * 1`, which behaves like `x`,
`1 + x`, which behaves like `x + 1`, and `1 - 1`, which behaves like `x - x`. By size 7 the
search has tried 370 candidates, kept 77, and found `(x * (x + x)) - 1`. It is right on
x = 3 and x = 4 as well, which it never saw.

**no-pruning** runs the same search keeping everything. Sizes 1, 3 and 5 alone produce 158
expressions, size 7 would need 2,160 more, and the budget of 1,000 candidates runs out part
of the way through. With the budget lifted the same program is found as candidate 1,471, four
times the work, and the gap widens with every size.

## Cost

With `k` kept expressions and `o` operators, the next size costs about `o · k²` candidates,
each run on `e` examples and compared against the bank. Without pruning `k` grows
exponentially in the size; with pruning it is bounded by the number of distinct output
vectors, which is still large but grows far more slowly. Memory is the bank: one row of
outputs per kept expression. The comparison against the bank is a linear scan here; a hash
table keyed on the outputs makes it constant time.

## Pitfalls

- **The examples are the whole specification.** In **too-few-examples** only x = 0 and
  x = 1 are given. `x + (x - 1)` fits both, is smaller than the intended program, and is
  returned. It is wrong on every held-out example. Nothing went wrong in the search: on
  those two inputs `x * x` behaves exactly like `x`, so squaring was pruned as redundant.
  One more example, x = 2, is the difference between this input and **found**.
- **Equivalence is relative to the examples.** Two expressions merged today may differ on an
  example added tomorrow. The bank has to be rebuilt when the examples change.
- **Smallest is a bias, not a guarantee.** Preferring small programs is a reasonable guess at
  what the user meant. It is still a guess, and held-out examples are the way to check it.
- **The language bounds the answer.** **outside-the-language** asks for 1, 2, 4, 8 on
  x = 0..3. The search tries 461 candidates up to size 7 and finds nothing. In fact no
  expression of any size works: every expression here is a polynomial with whole-number
  coefficients, and for those `p(3) − p(0)` is always a multiple of 3, while 8 − 1 is not.
  The enumerator cannot know that; it only reports that it ran out of sizes.
- **Order of enumeration decides which twin survives.** `x + 1` is kept and `1 + x` dropped
  only because it came first. The program returned is one of many equivalent spellings.
- **What this page is and is not.** The enumeration, the pruning and every count are real.
  The language, one variable, the constant 1 and three operators, is a toy chosen so that
  whole sizes fit on screen. A useful synthesiser needs a language rich enough to say what
  users want, and then the same search needs far stronger pruning or guidance.

## In practice

The best-known deployment is spreadsheet auto-fill: type two or three outputs and a
string-transformation program is synthesised and applied to the rest of the column. Those
systems search much richer languages and stay tractable by representing whole sets of
programs compactly and by ranking candidates with learned preferences rather than size
alone. In compilers, small-scale synthesis finds optimal instruction sequences
(superoptimisation). Code-generating language models attack the same problem from the other
side, proposing programs from a description; examples and tests are then used as they are
here, to filter the proposals, and the pitfall is the same: passing the examples shown is
not the same as being the program intended.
