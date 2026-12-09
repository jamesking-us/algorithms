## The idea

Start at the first element and compare each one with the target. Stop at the first match, or
when the elements run out.

Watch the pointer `i` walk from left to right. Every bar it leaves behind turns grey: it has
been checked and ruled out. The bar that matches turns orange.

## Why it works

Just before `a[i]` is read, every element to the left of `i` has been compared with the
target and is different from it.

So when `a[i]` matches, it is the **first** match. And when `i` runs off the end, every
element is known to differ, which proves the target is absent.

## Cost

| Case | Comparisons | When |
|---|---|---|
| Best | `1` | The target is the first element |
| Average | about `n/2` | The target is present, equally likely anywhere |
| Worst | `n` | The target is last, or absent |

Choose the **Not in the array** input: proving that something is missing costs a look at
every element. Nothing about the order of the values helps, because no order is assumed.

## Pitfalls

- **Searching inside a loop.** Looking up `n` values this way is `n × n` comparisons. Sort
  once and use binary search, or build a hash set.
- **Using `-1` as an index.** In Python `a[-1]` is the last element, not an error. Check the
  result before using it.
- **Wanting the last match.** This returns the first. Scan from the right for the last one.

## In practice

Python's `in` and `list.index`, C++ `std::find`, C# `Array.IndexOf` and Java's
`List.indexOf` are all linear searches. For unsorted data with no index it is the only
choice, and for a handful of elements it is often the fastest one too: it reads memory in
order and does almost no work per element.
