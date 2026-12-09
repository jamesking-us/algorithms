## The idea

Sort by the **first** digit, the way a person sorts a stack of forms by date: put every value
into one of ten groups by its leading digit, so that all the 1xx values come before all the
2xx values. Then sort each group on its own, by the next digit, and so on. A group of one
value is finished at once, and so is a group whose values have no digits left to compare.

Every call is a counting sort on one digit of one group, the bracket labelled `group`. It
counts how often each digit occurs in `count`, turns the counts into the position where each
digit's block starts, places every value into `aux` at the next free position of its block,
and copies the group back. The call stack shows each call's range and `place`: 100 for the
hundreds digit, 10 for the tens, 1 for the ones. A value with fewer digits counts as having
leading zeros, so 7 is 007 and goes into group 0 when sorting by hundreds.

## Why it works

After a call has distributed its group by the digit at `place`, every value in an earlier
block has a smaller digit there than every value in a later block. All of them agreed on the
digits above `place` (that is what put them in the same group), so the blocks are already in
their final order relative to each other. Only the order **inside** each block is left to
decide, and inside a block the values also agree on the digit at `place`, so sorting the
block by the remaining digits finishes the job. The recursion ends when a block has one value
or no digits remain.

## Cost

Each value is handled once per level, and each call also pays for the ten digits of `count`,
so the cost is `O(d(n + b))` for `d` digits in base `b`, as for LSD radix sort. The difference
is that MSD stops early. On **Three-digit values** the hundreds digit leaves only two groups of
two, and the tens digit splits both: three calls and 158 reads and writes, against 306 for
LSD radix sort on the same input, which must make all three passes over every value.

Its weak spot is the price of a call on a small group. In **Same leading digit** the first
call achieves nothing (all eight values are 5xx), and the tens digit leaves four groups of
two, each paying a full counting pass: six calls and 302 reads and writes for eight values.
**Repeated values** recurses into groups that no digit can split, down to the last digit.

Besides `aux`, a call needs `count` only until it has placed its values. So one shared
`count` will do: each call clears it before recursing, and keeps its block boundaries in a
small local list.

## Pitfalls

- **Small groups.** A counting pass over ten digits for two values is wasteful. Real
  implementations switch to insertion sort below a few dozen values.
- **Values of different lengths.** Numbers must be aligned on the right (leading zeros), or
  ranked by length first. Strings are aligned on the left instead, and a string that ends
  goes before every longer one: "car" before "card".
- **Leaving the group boundaries in `count`.** After the distribution `count` no longer
  holds the block starts; remember them before recursing, as `start` does here.

## In practice

MSD radix sort is the natural way to sort strings and other keys read from the front: it
looks only at as many characters as are needed to tell keys apart, so sorting a million URLs
that differ early touches few characters. It is the basis of the fastest string sorts
(American flag sort, which works in place, and multikey quicksort, its comparison-based
cousin), and of how a trie or a radix tree orders its keys.
