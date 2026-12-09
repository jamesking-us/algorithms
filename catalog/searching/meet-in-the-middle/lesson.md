## The idea

Is there a subset of the values that adds up to the target? Trying every subset of `n` values
means `2ⁿ` sums: 256 for the 8 values here, a trillion for 40. Meet in the middle splits the
values into a **left half** and a **right half**, lists every subset sum of each half
separately, and then looks for a left sum and a right sum that together make the target.

On screen the two halves are bracketed in `values`. Below, `left sums` is filled first: entry
`mask` is the sum of the subset whose bits are set in `mask`, and each new value doubles the
list by adding itself to every sum so far. `right sums` is built in **sorted order**: the old
sums and the old sums plus the new value are two sorted lists, and they are merged from the
back. Then the pointer `i` walks the left sums, `need` shows what the right half must supply,
and a binary search of the right sums looks for it. Left sums with no partner turn grey. A
match marks both sums and the chosen values, and `subset` spells them out.

## Why it works

Every subset of all the values is one subset of the left half together with one subset of the
right half, and its sum is the sum of the two parts. So a subset adds up to the target exactly
when some left sum `s` has the partner `target − s` among the right sums. Trying every left sum
and searching for its partner covers every subset without listing them.

The right sums come out sorted because each step merges two sorted lists. Merging from the back
is safe: the place written next never lies before an old sum that is still to be read, and when
it is that sum's own place, the sum has just been read.

## Cost

With `m = 2^(n/2)` sums per half, listing both costs `O(m)`, and the `m` binary searches cost
`O(m log m) = O(n · 2^(n/2))`. The Variables panel compares the 256 sums of brute force with the
32 listed here. For 40 values that is about a trillion against two million. The price is memory:
`O(2^(n/2))` sums must be stored.

**The right half alone** is found at once, by the empty left subset. **The left half alone** is
found when the right half adds nothing: its partner is the right sum 0. **No subset adds up**
tries all 16 left sums.

## Pitfalls

- **Memory.** Halving the exponent of the time costs an exponent's worth of space. For 40 values,
  2⁴⁰ sums are hopeless but two lists of 2²⁰ fit easily; for 80 values even the lists do not.
- **Sorting cost.** Sorting the right sums with an `O(m²)` method undoes the gain. Build them
  sorted, as here, or use an `O(m log m)` sort.
- **Small targets.** When the values and the target are small integers, a dynamic programme over
  the possible sums takes `O(n · target)` and wins easily.
- **Counting instead of finding.** To count the subsets, each binary search must count the
  whole run of equal right sums, not stop at the first one.

## In practice

Horowitz and Sahni introduced the method in 1974 for the knapsack problem, and Schroeppel and
Shamir later reduced its memory to `O(2^(n/4))`. In cryptography a meet-in-the-middle attack
breaks double encryption with two keys in about the time of one key search, which is why
"double DES" was never used and triple DES was. The same idea appears as bidirectional search in
graphs, which grows a search from both ends until they meet, and as the baby-step giant-step
algorithm for discrete logarithms.
