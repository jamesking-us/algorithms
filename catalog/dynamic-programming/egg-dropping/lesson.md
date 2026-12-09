## The idea

A building has `f` floors. An egg dropped from some floor and above breaks; from any floor
below it survives. Broken eggs are gone, eggs that survive can be dropped again, and you have
`e` eggs. How many drops do you need to be **sure** of finding the highest safe floor, however
the eggs land?

With one egg there is no choice: try floor 1, then 2, then 3, and so on, because if the only
egg breaks after skipping a floor, that floor is never tested. With plenty of eggs, binary
search works. In between, the answer needs a table.

The `drops` table has a row for each number of eggs and a column for each number of floors
still to test. Each cell holds the fewest drops that are always enough. Column 0 is all 0:
with no floors left there is nothing to test. The `1 egg` row is the floor count itself.

To fill a cell for `e` eggs and `f` floors, try every floor `x` for the first drop. Two cells
are read for each:

- **It breaks.** The answer is below `x`: `x − 1` floors remain, with `e − 1` eggs. That cell is
  one row up.
- **It survives.** The answer is above: `f − x` floors remain, with all `e` eggs. That cell is
  in the same row, further left.

You do not choose which happens, so a first drop at `x` costs 1 plus the larger of the two.
The cell gets the smallest such cost over all `x`.

At the end the algorithm follows its own strategy along its worst case, marking the cells it
passes in orange and saying in the caption where each drop happens. In **Two eggs, ten
floors** the drops are at floors 4, 7, 9 and 10: each survives, and each jump is one floor
shorter than the last. If an egg breaks, the other must test the floors just skipped one by
one, and every drop already made leaves one fewer drop for that.

## Why it works

Whatever the strategy, its first drop is from some floor `x`, and after it the situation is
exactly a smaller instance: `x − 1` floors with one egg fewer, or `f − x` floors with the same
eggs. An adversary can always choose the worse outcome, and from there the best you can do is
an optimal strategy for that smaller instance. So

`drops[e][0] = 0`, `drops[1][f] = f`, and
`drops[e][f] = 1 + min over x of max(drops[e−1][x−1], drops[e][f−x])`.

Both cells read are for fewer floors or fewer eggs, so they are already filled: rows top to
bottom, each left to right.

Compare the `2 eggs` and `3 eggs` rows in **Three eggs, twelve floors**: twelve floors need 5
drops with two eggs but only 4 with three. In **Four eggs, seven floors: binary search** the
eggs no longer matter: 3 drops, the same as halving the floors each time.

## Cost

There are e × f cells and each tries up to `f` first floors: **O(e·f²)** time and **O(e·f)**
space.

This topic uses the eggs × floors table because it follows directly from the question and
shows the worst case at work. The same problem turned round is much cheaper. Ask instead how
many floors `m` drops and `e` eggs can settle: one drop splits them into what a break can
settle, `F(m−1, e−1)`, the floor itself, and what survival can settle, `F(m−1, e)`, so
`F(m, e) = F(m−1, e−1) + 1 + F(m−1, e)`. The answer is the smallest `m` with `F(m, e) ≥ f`, in
O(e · m) time, where `m` is at most `f` and only about log₂ f when eggs are plentiful. The
tests check the table against this formula.

## Pitfalls

- **The worst case, not the average.** The question asks for a guarantee, hence the `max`.
  Minimizing the expected number of drops is a different problem with a different answer.
- **Floors versus outcomes.** With `f` floors there are `f + 1` possible answers, from "even
  floor 1 breaks it" to "even the top floor is safe". Off-by-one errors here are common.
- **Dropping at the middle is wrong with few eggs.** With two eggs and 100 floors, starting at
  floor 50 can cost 50 drops; the table's strategy starts at 14 and never needs more than 14.

## In practice

Egg dropping is a model for testing with a limited budget of destructive trials: finding the
load at which a part fails with few spare parts, or finding which commit introduced a fault
when each test run is expensive and some kinds of failure end the test. The moves × eggs
recurrence is the one to use for large inputs; its values are sums of binomial coefficients,
`F(m, e) = C(m, 1) + C(m, 2) + … + C(m, e)`.
