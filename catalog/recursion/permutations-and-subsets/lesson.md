## The idea

Two questions come up again and again: in how many orders can these things be arranged, and
which of them should be chosen? Listing every answer takes two small recursions of the same
shape: decide one thing, then let a recursive call decide the rest.

**Permutations** come first. Position `k` receives each remaining value in turn, by swapping
it in. The recursive call arranges the positions after `k`, and then the swap is undone. The
bar labelled `rest` covers the positions that are not fixed yet. When it disappears every
position is fixed, and one permutation is counted.

**Subsets** follow. For the value at `k` there are two choices: take it (highlighted) or
leave it out (greyed). Each choice is followed by a recursive call that decides the values
after `k`. When every value is decided, one subset is counted.

## Why it works

For permutations, two statements hold whenever `permute(k)` is called and again when it
returns: the positions before `k` are as the caller left them, and the positions from `k`
onwards hold exactly the values not used yet. The second swap is what restores the array on
return. So each turn of the loop starts from the same arrangement and puts a different value
in position `k`, and no permutation is produced twice or missed.

For subsets, each counted result is the outcome of one yes or no per value. Different
sequences of answers give different subsets, and every sequence is followed.

## Cost

There are `n!` permutations and `2ⁿ` subsets, so the output itself is the cost.

| Values | Permutations | Subsets |
|---|---|---|
| 3 | 6 | 8 |
| 4 | 24 | 16 |
| 10 | 3,628,800 | 1,024 |
| 20 | about 2.4 × 10¹⁸ | 1,048,576 |

The recursion adds only a constant factor: with four values, `permute` is called 65 times
for 24 permutations and `choose` 31 times for 16 subsets. The stack never holds more than
`n + 1` frames.

## Pitfalls

- **Forgetting the swap back.** The next choice then starts from a scrambled array, and
  some permutations appear twice while others never appear.
- **Keeping the array instead of a copy.** Every stored result is then the same array, and
  at the end they all show its final contents.
- **Repeated values** give repeated permutations. Skip a value that has already been tried
  in the current position.
- **The order is not alphabetical.** With 1, 2, 3 the swapping method produces 3 2 1 before
  3 1 2.
- **Swapping a position with itself** is not a mistake. It is the choice "leave this value
  where it is", and the caption says so.

## In practice

Brute force over all orders or all subsets is the honest first solution to many puzzles and
the reference that faster algorithms are tested against. It stops being usable at about 11
values for orders and about 25 for subsets. Libraries provide it ready-made: `itertools` in
Python, `std::next_permutation` in C++. Subsets are often enumerated by counting in binary,
one bit per value. Heap's algorithm produces each permutation from the last with a single
swap.
