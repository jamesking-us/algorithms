## The idea

A skew heap is a leftist heap with the bookkeeping removed. It is a heap-ordered binary
tree, and every operation is a merge, but nodes store no null-path length and the tree
keeps no shape rule at all. Instead, merge swaps the children of *every* node it passes,
unconditionally.

**Merge** of two heaps `a` and `b`:

1. If the root of `b` is smaller, swap the names, so `a` has the smaller root. It stays on
   top.
2. Cut off `a`'s right subtree and merge it with `b`, recursively. The call stack shows
   one `merge` frame per step down the right spines.
3. Put the result on the *left* of `a`, and move `a`'s old left child to the right.

**Insert** merges the heap with a one-node heap, **extract-min** removes the root and
merges its two subtrees, and **union** merges two whole heaps. On screen, the variables
show the size of each heap and the length of its right spine, the path from the root that
always goes right. That is the path a merge walks.

## Why it works

Heap order is kept for the same reason as in a leftist heap: the smaller root stays on
top at every step, and nothing else moves relative to its ancestors.

The swap is what keeps merges short, but only on average over a sequence of operations.
A single right spine can be long, so a single merge can be slow. Sleator and Tarjan's
argument counts *heavy* nodes: a node is heavy if it holds more than half of the nodes of
its parent's subtree, and the potential is the number of heavy nodes that are right
children.

- On a right spine, the light nodes halve the subtree size at every step, so there are at
  most `log₂ n` of them.
- Every heavy node the merge passes is a right child before the swap and a left child
  after it, so each one lowers the potential by one and pays for its own step.
- A swap can make a new heavy right child only below a light node of the path, at most
  one per light node.

So a merge costs at most the light nodes on the two spines, plus the new heavy nodes,
plus a constant: `O(log n)` amortised per operation. The swap must be unconditional for
this to work: the heavy nodes are exactly the ones a lazy rule would leave on the right.

## Cost

Every operation is `O(log n)` amortised. A single operation can take `O(n)`, for example
a merge right after a sequence of inserts that built a long right spine. Finding the
minimum is `O(1)`, and the heap needs no field beyond the two child links.

The inputs are the same as in the leftist heap, so the two can be compared step by step.

- **Merge a heap of 6 and a heap of 7, then take the smallest.** The two heaps grow
  without any check: after five inserts `H1` has a right spine of 3, and so does `H2`
  after six, which no leftist heap with fewer than seven nodes can have. The union still
  takes only three `merge` calls, and taking out 7 takes four.
- **Eight keys in falling order make a long left path, then two inserts and two
  extractions.** As in the leftist heap the falling keys build a path of eight down the
  left. The first insert, 45, swaps that path to the right of the root, so the right spine
  grows to 2. From then on each operation takes two calls.
- **Twelve keys in rising order, then take the two smallest.** Each new key travels down
  the right spine and the swaps along the way keep pushing old right subtrees to the
  left. The spine stays at 3 through both extractions, where the leftist heap drops to 2;
  the amortised bound allows a few more steps than the leftist worst case.

## Pitfalls

- **Swapping only when needed.** Swapping only when the right side looks bigger is a
  different structure with no guarantee; the analysis needs the swap at every node on the
  path.
- **Recursion depth.** A single merge can walk `O(n)` nodes, so a recursive merge can
  overflow the stack on an adversarial sequence. Production code merges iteratively: it
  walks both right spines, collects the nodes, then links them bottom up.
- **Worst-case latency.** The bound is amortised. A skew heap is a poor choice where every
  single operation must be fast, as in real-time code.

## In practice

Skew heaps are attractive for their size and simplicity: no balance field and a merge of
a few lines. They are common in functional languages and in course exercises, and they
were one of the first data structures analysed with amortisation (Sleator and Tarjan,
1986). Where a mergeable priority queue is needed in practice, pairing heaps are usually
faster; where no merge is needed, an array-based binary heap is.
