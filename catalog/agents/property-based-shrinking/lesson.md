## The idea

A unit test checks one input against one expected output, so it only finds the bugs its
author thought of. **Property-based testing** turns this around. You state a property that
must hold for *every* input ("the largest element is at least as big as each element",
"sorting keeps the length"), and the framework generates random inputs looking for one that
breaks it. This is a kind of **test generation**: the cases are produced by the machine, and
the person supplies the rule that judges them. The rule is a **deterministic check**: the
same list gives the same verdict every time, with no model's opinion involved, which is what
makes it usable as a gate on code an agent wrote.

A random failing input is usually large and full of irrelevant detail. **Shrinking** repairs
that. Starting from the failing input, try smaller variants; whenever a variant still fails,
keep it and start again from there. Here two moves are tried: drop one element, and halve one
number. When no move produces a failure, what is left is reported.

The `candidates` table grows one row per list tried: first the random tests, then each
`drop` and `halve` that shrinking attempts. The last column says whether the property holds.
A "yes" means the candidate is discarded; a "no" means it still fails and is kept, and the
final one is marked as the smallest found. Everything shown is the real mechanism, run on three small
functions with planted bugs. There is no model in this topic at all; the random lists come
from a seeded generator, so a run can be replayed exactly.

## Why it works

Shrinking is a greedy descent. Every kept step makes the list shorter or one of its numbers
smaller, so it must stop, and it stops at a list that fails while all of its one-step
variants pass. Such a list is locally minimal: each remaining element and each remaining bit
of magnitude is needed for the failure. That makes the bug far easier to read.

- **off-by-one**: a `largest` that never looks at the last element. Test 2 fails with
  [1, 3, 6]. Shrinking ends at [0, 1]: two elements, the larger one last. The
  counterexample states the bug.
- **lost-tail**: a `sum` that adds only the first three numbers, checked against the sum of
  the reversed list. [2, 0, 3, 0, 1] shrinks to [0, 0, 0, 1]: exactly four elements with
  something non-zero in the fourth.
- **local-minimum**: a sort that drops repeated values. [4, 4, 1, 3, 5] shrinks to [4, 4].
  The smallest failing list of all is [0, 0], but halving one 4 gives [2, 4], which passes,
  so this shrinker cannot get there. It would need a move that changes two numbers at once.
- **hidden-bug**: the `sum` bug again, but lists are at most three long. All 8 tests pass.
  The bug is still there; the generator can never produce an input that shows it.

## Cost

Each candidate costs one run of the function under test. Generation runs a fixed number of
tests. A shrinking pass tries O(n) drops and up to O(n log v) halvings for a list of n numbers
below v, and there can be O(n log v) passes in the worst case. In practice the list collapses
quickly: 13 to 15 lists are tried in each of these inputs, the random tests included. The
bounds in the header count runs of the function for t tests.

## Pitfalls

- **Passing is not proof.** **hidden-bug** passes every test. Random testing only samples the
  inputs the generator can reach, with the frequencies it gives them.
- **Generators need thought.** Uniform random numbers almost never produce duplicates, empty
  lists, or boundary values. Good generators are biased towards such cases.
- **The property can be wrong, or weak.** "The output has the same length" accepts a sort
  that returns its input unchanged. Useful properties pin down more: the output is ordered
  and is a rearrangement of the input.
- **Shrinking finds a local minimum.** As **local-minimum** shows, the result depends on the
  moves available. Real shrinkers have many more moves and still make no promise.
- **Keep the seed.** A failure that cannot be replayed is nearly worthless. Record the seed,
  or better, add the shrunk case to the ordinary tests.

## In practice

QuickCheck introduced the idea for Haskell around 2000, and most languages now have a
library in its style. Later designs shrink the random choices that produced the input, not
the input itself, so every generator gets shrinking for free. Property tests pair well with
coding agents: a person writes or reviews a handful of properties, and the agent's code has
to survive thousands of generated cases instead of the few examples the agent would write
for itself.
