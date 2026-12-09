## The idea

A **set** is a collection in which a value is either present or not: there are no
duplicates and no positions. Its one essential question is "is this value in the set?",
and a **hash set** answers it in constant time on average, by hashing the value to the one
bucket it could be in. How the table does that is the subject of the hash table topics.
This topic is about what the question is good for.

Two everyday tasks are shown, and the input chooses which:

- **Remove duplicates.** Walk along the sequence. For each value, ask the set. If the value
  is not there, add it to the set and copy it to the result; if it is, skip it.
- **Intersection.** Put every value of sequence `a` in the set. Then walk along `b` and ask
  the set about each value: the ones it has are in both sequences.

On screen the sequences are the bars at the top, with a pointer under the value being
handled. The set is the row of buckets below them, and the Result panel collects the answer.
A bar turns orange when its value goes to the result and grey when it is skipped.

## Why it works

For **remove duplicates**, the set always holds exactly the distinct values among those the
pointer has passed. So the value under the pointer is a repeat precisely when the set
already has it, and the result receives each value at its first appearance, in the original
order.

For **intersection**, after the first pass the set holds exactly the distinct values of
`a`, so a value of `b` is common to both precisely when the set has it. To report each
common value once even if `b` repeats it, a value is taken out of the set when it is
reported. In **Duplicates on both sides** the second 2 in `b` finds its bucket empty and is
skipped.

**Same bucket is not the same value** makes a point that is easy to miss: 5, 13, 21 and 29
all land in bucket 5 of 8, yet they are different values and all four are kept. The hash
only says where to look. The set then compares the keys in that bucket's chain one by one,
and only an equal key counts as "seen before".

## Cost

| Task | Average | Worst case | Extra space |
|---|---|---|---|
| Remove duplicates from n values | O(n) | O(n²) | O(n) |
| Intersect n values with m values | O(n + m) | O(nm) | O(n) |

Every step is one membership test, and a test costs O(1) on average. Without a set, each
value would have to be compared with all the values kept so far, which is O(n²) when most
values are distinct: for a million distinct values, around five hundred billion comparisons
instead of a million tests. Sorting first is the other alternative, at O(n log n), but it
gives up the original order.

The worst case needs every value to fall in the same bucket, so that each test walks one
long chain. The set here keeps the number of buckets it was given; a real one grows as it
fills, which keeps the chains short.

## Pitfalls

- **Testing and then adding as two operations.** That hashes the value and walks the chain
  twice. `add` already has to search, so let it report whether the value was new, as here.
- **Expecting the set to remember order.** The result is in order because the sequence was
  walked in order. Reading the values back out of the set would give them in bucket order.
- **Reporting a common value twice.** If `b` contains it twice, a plain membership test
  succeeds twice.
- **Putting the longer sequence in the set.** The set costs memory for every distinct value
  in it, so build it from the shorter sequence and walk the longer one.
- **Confusing a collision with a duplicate.** Two values in the same bucket are equal only
  if their keys are equal.

## In practice

Python has `set`, C++ `std::unordered_set`, C# `HashSet<T>` and Java `HashSet`, which is
built on a `HashMap`. All offer intersection directly: `a & b` in Python, `IntersectWith` in
C#, `retainAll` in Java.

To remove duplicates and keep the order, Python programmers write
`list(dict.fromkeys(values))`, which works because a `dict` remembers insertion order.
Java's `LinkedHashSet` is a hash set that remembers insertion order, for the same purpose.

Databases use the intersection idea on a large scale: a **hash join** builds a hash table
from the smaller of two tables and then tests each row of the larger one against it.
