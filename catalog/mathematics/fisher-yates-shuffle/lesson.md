## The idea

Shuffle the way names are drawn from a hat. Draw one of the remaining values at random and
put it in the last free place. Repeat until every place is taken.

The array is its own hat. The bar labelled `unshuffled part` covers the values still in it,
on the left. Each step picks a random position `j` under the bar and swaps that value with
the last value of the part, at position `i`. That place is now final and turns green, and
the unshuffled part shrinks by one. When a single value is left, it has nowhere else to go.

## Why it works

After each step, the green places hold values chosen so that every possible selection, in
every possible order, is equally likely.

The first step puts each of the `n` values in the last place with probability `1/n`. The
second chooses among the `n - 1` that remain, each with probability `1/(n - 1)`, and so on.
A particular final order therefore comes up with probability
`1/n × 1/(n - 1) × … × 1/2 = 1/n!`. There are `n!` orders, so they are all equally likely.

Seen another way: the algorithm makes `n × (n - 1) × … × 2` different sequences of random
choices, each equally likely, and every sequence leads to a different order.

Notice that `j` may be equal to `i`. A value must be allowed to stay where it is. In
**The same ten values, another seed**, four of the nine swaps exchange a position with
itself.

## Cost

One pass: `n - 1` random numbers and `n - 1` swaps. `O(n)` time and no extra memory.

## Pitfalls

- **Choosing `j` from the whole array every time.** This looks more random and is not. It
  makes `nⁿ` equally likely sequences of choices, and they cannot be shared evenly among
  `n!` orders. For three values that is 27 sequences for 6 orders.
- **Leaving out `j = i`.** Then no value can keep its place, and most orders never appear.
- **Sorting with a random comparison** is biased, slower, and can crash a sort that expects
  consistent answers.
- **The generator limits the shuffle.** A generator started from a 32-bit seed can produce
  at most 2³² different shuffles, and a deck of cards has about 2²²⁶ orders. Games played
  for money need a cryptographic generator.
- **Turning a random number into a position.** Taking the remainder, as the generator used
  here does, favours small results very slightly. Careful libraries draw again instead.
- **The same seed gives the same shuffle.** **Ten values in order** and
  **The same ten values, another seed** differ in nothing but the seed. That is what you
  want in a test and not what you want in a game.

## In practice

This is the algorithm behind `random.shuffle` in Python, `Collections.shuffle` in Java,
`std::shuffle` in C++ and `Random.Shuffle` in .NET. Stopping after `k` steps gives a random
sample of `k` values without shuffling the rest. A variant that builds the shuffled copy
while reading the input needs no second pass, and reservoir sampling extends the idea to
inputs whose length is not known in advance.
