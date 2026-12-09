## The idea

A Fibonacci heap is a min-heap that puts off work for as long as it can. It is a list of
heap-ordered trees, the root list, with a pointer `min` to the smallest root. Unlike a
binomial heap, it does not care how many trees there are, or what shape they have, until
the minimum is taken out.

On screen, the roots hang below the head node `H`, in the order they joined the root list.
The variables show the `size` of the heap and the number of `roots`.

- **Insert** adds a one-node tree to the root list and compares it with `min`. Nothing
  else happens.
- **Extract-min** removes the `min` root and moves its children up into the root list.
  Then it does all the postponed work at once: it **consolidates**, linking roots of the
  same degree, larger key under smaller, until no two roots have the same degree. The
  pointer `w` walks the root list, and the tags `A[0]`, `A[1]`, … mark the root of each
  degree seen so far: that is the degree table. When `w`'s tree has a degree that is
  already in the table, the two are linked, the entry is cleared, and the bigger tree tries
  the next entry. A scan of the few roots left then finds the new minimum.
- **Decrease-key** lowers a key in place. If the node is now smaller than its parent, it is
  **cut** off with its subtree and becomes a root. Its parent is then **marked**, drawn
  black, to say it has lost a child. A parent that is already marked and loses a second
  child is cut too, and the same check moves up to its parent: this is the **cascading
  cut**. Roots are never marked.

## Why it works

Order is easy: a link puts the larger root under the smaller one, and a cut only ever
removes a node from under its parent, so every tree stays heap-ordered, and the minimum is
always a root.

The marks are what make the heap fast. They guarantee that a node never loses more than
one child while it is someone's child. From this it follows that the `i`-th child of any
node, counted in the order they were linked, has degree at least `i − 2`. So a node of
degree `k` has at least `F(k+2)` nodes below it, counting itself, where `F` is the
Fibonacci sequence: hence the name. Fibonacci numbers grow like `1.618^k`, so no degree can
exceed about `1.44 log₂ n`, and after consolidation there are at most that many roots.

## Cost

The costs are amortised: the slow operations are paid for by the cheap ones before them.
Each root in the list stands for one unit of credit, and each marked node for two.

- Insert is `O(1)`: one new root, one unit of credit.
- Extract-min is `O(log n)` amortised. Consolidating `r` roots takes `O(r)` links and
  table checks, but each link removes a root, so the work is paid by the credit of the
  roots that the inserts and cuts created. What is left is `O(log n)`, the size of the
  table.
- Decrease-key is `O(1)` amortised. A cascading cut can climb many levels, but each extra
  cut unmarks a node, which releases the credit that marking it put down.

The three inputs follow one heap from start to finish:

- **Nine lazy inserts, then one extract-min consolidates** inserts nine values, which gives
  nine roots and no other structure. Extracting 3 leaves eight, and consolidation links them
  in pairs, then pairs of pairs, into a single tree: `roots = 1`.
- **Decrease-key: no cut, then a cut that marks the parent** builds the same tree and then
  lowers 46 to 30. Its parent is 29, so nothing moves. Lowering 52 to 5 makes it smaller
  than its parent 41: 5 is cut and becomes the new minimum, and 41 turns black.
- **A cascading cut: marked parents are cut too** consolidates sixteen values into one
  tree. Lowering 56 to 4 cuts it from 19, which is marked; lowering 74 to 6 cuts it from
  11, which is marked. Lowering 42 to 3 cuts it from 19, which is marked already, so 19 is
  cut too, and so is its parent 11. The heap ends with six roots.

## Pitfalls

- **Forgetting the cascading cut.** Without it, decrease-key can strip a tree down to a
  long thin path. Degrees are then no longer bounded by `log n`, and extract-min loses its
  bound.
- **Unmarking.** A node that becomes a root, by a cut or by having its parent removed in
  extract-min, must lose its mark. A node that is linked under another root starts fresh
  too.
- **Finding the node.** Decrease-key needs a handle to the node. A heap that only offers
  "decrease the key with value v" has to search for it, which costs `O(n)`. This code keeps
  a table from key to node.
- **Constant factors.** Each node needs a parent, a child, two sibling pointers, a degree
  and a mark. The amortised bounds hide that bookkeeping, and the cache misses of chasing
  pointers.

## In practice

Fibonacci heaps give the best known bounds for Dijkstra's algorithm, `O(m + n log n)`, and
for Prim's algorithm, because those run decrease-key far more often than extract-min.
Benchmarks rarely favour them, though: a binary heap, or a pairing heap, which is simpler
and has no marks, is usually faster on real graphs. Fibonacci heaps appear in the Boost
Graph Library and in some theory-driven code, and they are the classic example of
amortised analysis with a potential function.
