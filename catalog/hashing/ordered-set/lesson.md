## The idea

A [hash set](../hash-set/) answers one question: is this key here? It answers it fast because
it scatters the keys, and scattering throws away their order. Ask it for the smallest key, or
the key just below 42, and it can only look at every bucket.

An **ordered set** keeps the keys in order and so can answer questions about neighbours:

- **first** and **last**: the smallest and the largest key.
- **floor(x)**: the largest key that is x or smaller. **ceiling(x)**: the smallest key that is
  x or larger. Between them they give the nearest key on either side of any value, whether or
  not the value is in the set.
- **range(low, high)**: every key from low to high, in increasing order.

The usual way to build one is a [binary search tree](../../trees/binary-search-tree/): smaller
keys to the left of every node, larger keys to the right. That is what is on screen. Adding
and looking up a key are exactly as in that lesson; this one is about the three questions a
hash set cannot answer.

## Why it works

**First and last.** The smallest key has nothing to its left, so start at the root and go
left until there is no left child. The largest is the same to the right. Watch **Smallest and
largest, as keys arrive**: adding 20 and 90 changes both answers without any bookkeeping,
because the answer is a place in the tree and not a stored value.

**Floor.** Walk down from the root carrying the best key seen so far, shown as `best`.

- If the key here is larger than x, it is no use, and neither is anything to its right. Go
  left.
- If the key here is x or smaller, it is a candidate, and the best so far: every earlier
  candidate was passed by going right, so this one is larger than all of them. Anything
  better must be larger still, so go right.

In **Nearest keys**, floor(42) passes 50 (too large), takes 30, then takes 40, then finds 45
too large and falls off the tree: the answer is 40. Ceiling is the mirror image, and for 42
it ends on 45. One walk from root to leaf settles each. A key that is present is its own
floor and ceiling, and the walk stops on it.

**Range.** Visit the tree in order (left subtree, node, right subtree), but skip what cannot
matter: do not go left from a node whose key is already at or below `low`, and do not go
right from one at or above `high`. In **Every key in a range**, the query 33 to 62 reports
six keys, shown in orange and written to `result` in increasing order, and never touches 20,
80 or anything beneath them. The nodes visited are the ones on the two paths down to the ends of
the range, plus the keys reported.

## Cost

| Operation | Balanced tree | This tree, worst case |
|---|---|---|
| add, contains | O(log n) | O(n) |
| first, last, floor, ceiling | O(log n) | O(n) |
| range reporting k keys | O(log n + k) | O(n) |
| Space | O(n) | O(n) |

Every operation walks one path from the root, or two for a range, so its cost is the height
of the tree. **Keys arriving in order** shows the catch: 10, 20, …, 70 added in order make a
chain, and floor(65) reads every node. The tree in this lesson does nothing about that, to
keep the three queries in plain view. A library's ordered set is a
[red-black tree](../../trees/red-black-tree/) or a relative, which keeps the height near
log₂ n whatever the order of arrival; the queries are unchanged.

A hash set does add and contains in O(1) expected time. The ordered set pays a factor of
log n for them and gets the order in return.

## Pitfalls

- **Stopping at the first candidate.** In floor(42) the first key small enough is 30, but 40
  is better. Keep walking until the tree runs out.
- **Getting the strictness wrong.** floor and ceiling include x itself. The strict versions
  (`lower` and `higher` in Java) must go on past an equal key instead of stopping on it.
- **Pruning a range with the wrong comparison.** Go left when `low < key`, right when
  `key < high`. Using ≤ is still correct but visits subtrees for nothing; reversing a test
  loses keys.
- **Changing a key in place.** A key's position is its value. Mutating an object that is in
  an ordered set, in the fields its comparison uses, leaves it filed in the wrong place and
  lookups start to miss.
- **Expecting order from a hash set.** Iterating a hash set gives the keys in bucket order,
  which can change when the table grows.

## In practice

Java's `TreeSet` and C++'s `std::set` are red-black trees, C#'s `SortedSet<T>` likewise, and
all offer these queries: `floor`/`ceiling`/`subSet` in Java, `lower_bound`/`upper_bound` in
C++, `GetViewBetween` in C#. Python has no ordered set in its standard library; code there
keeps a sorted list and uses `bisect`, which finds a floor in O(log n) but inserts in O(n).

Typical uses are anything about neighbours in a sorted order: the next free time slot after
a given time, the price levels of an order book, the nearest server on a
consistent-hashing ring, the events in a sweep line. Databases do the same job on disk with
[B-trees](../../trees/b-tree/), whose range scans are why an index helps `BETWEEN` queries.
With a subtree size kept in each node, the same tree also answers "how many keys are below
x?" and "what is the k-th smallest?" in O(log n).
