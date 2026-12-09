## The idea

A **subsequence** keeps some of the values in their original order and drops the rest. The
task is to find the longest one whose values strictly increase.

There are two rows of bars. The top row, `a`, is the input. The bottom row, `length`, is the
table: `length[i]` is the length of the longest increasing subsequence that **ends at**
`a[i]`.

Fill the table from left to right. For each position `i`, shown by the pointer, compare
`a[i]` with every earlier value `a[j]`. Whenever `a[j]` is smaller, `a[i]` could come
straight after the best subsequence ending at `a[j]`, which would give length
`length[j] + 1`. Take the best of those offers, or 1 if no earlier value is smaller.

The answer is the largest entry of `length`, wherever it is. For each position the code
remembers which `j` made the best offer. At the end it follows those links back from the
largest entry, and the bars it passes turn orange.

## Why it works

The recurrence is

`length[i] = 1 + max(length[j])` over every `j < i` with `a[j] < a[i]`,

and just 1 when there is no such `j`.

Take a longest increasing subsequence that ends at `a[i]`. If it has more than one value, the
value before `a[i]` is some `a[j]` with `j < i` and `a[j] < a[i]`. The part up to `a[j]` must
itself be a longest increasing subsequence ending at `a[j]`; if it were not, a longer one
could be swapped in. Trying every such `j` covers every case.

The words "ends at" matter. "The longest increasing subsequence of the first `i` values" is
not enough to build on: without knowing its last value there is no telling whether the next
value can extend it. Fixing the last element makes each subproblem self-contained.

## Cost

Position `i` is compared with all `i` positions before it: n(n − 1)/2 comparisons in total,
**O(n²)** time and **O(n)** space. The Comparisons counter reaches 45 for ten values.

A faster method runs in O(n log n). It keeps, for each length, the smallest value that can
end an increasing subsequence of that length, and places each new value by binary search.

## Pitfalls

- **The answer is not the last entry.** It is the maximum of the table. The longest
  subsequence can end anywhere.
- **Strict or not.** With repeated values, `<` and `<=` give different answers. Choose the
  **Repeated values** input: here equal values never extend each other.
- **Subsequence is not a contiguous run.** The longest run of neighbouring increasing values
  is a different and much easier problem.
- **More than one answer.** Several subsequences can share the longest length. This version
  keeps the earliest `j` among equal offers and the earliest end among equal lengths.

## In practice

Production code uses the O(n log n) method, known as patience sorting after the card game
it resembles. "Patience diff" finds the longest increasing subsequence of matching unique
lines to anchor a file comparison. Genome aligners use it to pick the largest consistent
chain of matches between two sequences. And for a list of distinct values, `n` minus the
length of the longest increasing subsequence is the fewest values that must be moved to
sort it.
