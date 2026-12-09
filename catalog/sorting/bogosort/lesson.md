## The idea

Check whether the values are in order. If not, shuffle them at random and check again.
Repeat until a shuffle happens to come out sorted.

The check compares neighbours from the left and stops at the first pair out of order, so most
checks end after one or two comparisons. The shuffle is Fisher-Yates: for each position from
the right end down to the second, swap it with a random position at or before it (a position
that draws itself does not move). The Variables panel counts the shuffles. The random numbers
come from the shared generator, seeded by the input, so every language makes the same
shuffles. To keep the trace watchable, the sort gives up after 40 shuffles.

## Why it works

It is correct for the trivial reason that it stops only when the check passes. It ends with
probability 1 because each Fisher-Yates shuffle makes every order of the values equally
likely, independently of the shuffles before: with `n` distinct values each shuffle is
sorted with probability `1/n!`, and the chance of missing forever is zero. But there is no
bound on how long it takes. Any given run can be as long as you like.

## Cost

The number of shuffles is geometric with success probability `1/n!`, so its expected value is
`n!`: 6 for three values, 24 for four, 120 for five, 3,628,800 for ten. Each shuffle costs
`n - 1` random draws and up to `n - 1` swaps, and each check about `e - 1 ≈ 1.7`
comparisons on average, so the expected cost is about `n · n!`. That outgrows every
polynomial, and even `2ⁿ`.

- **Three values** happens to need exactly the expected 6 shuffles.
- **Four values** needs 24, again exactly the expected number, with 47 comparisons and 44 swaps.
- **Four values, unlucky** uses another seed and is still unsorted after 40 shuffles. That
  happens in about one run in six: `(23/24)⁴⁰ ≈ 0.18`.
- **Repeated values** sorts sooner, after 7 shuffles: with two 10s and two 20s, 4 of the 24
  orders are sorted, so a shuffle succeeds with probability `1/6`.

The best case is input that is already sorted: one check, `n - 1` comparisons, no shuffles.

## Pitfalls

- **A biased shuffle.** Swapping each position with a random position anywhere in the array
  (not just up to itself) makes some orders more likely than others. For bogosort that only
  changes the waiting time; in a card game or a randomized algorithm it is a real bug.
- **Reseeding inside the loop.** A generator reseeded with the same value repeats the same
  shuffle forever, and the sort never ends.
- **Running it on real data.** Even 12 values take about 479 million shuffles on average.

## In practice

Bogosort is a joke and a teaching device: the standard example of a correct but useless
algorithm, and of the difference between "terminates with probability 1" and "terminates in
bounded time". Its relatives are serious: Las Vegas algorithms such as randomized quicksort
also use randomness and always answer correctly, but their running time is concentrated
tightly around a good expected value. Shuffling itself, done right, is how card games,
A/B tests and randomized algorithms get an unbiased order.
