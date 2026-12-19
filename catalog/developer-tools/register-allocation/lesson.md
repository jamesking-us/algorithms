## The idea

A compiler's intermediate code uses as many temporaries as it likes. A processor has a
handful of registers. **Register allocation** decides which temporary lives in which
register, and which ones must be **spilled**: kept in memory and loaded when needed, which
is much slower.

Two temporaries can share a register if they are never needed at the same time. So the
first step is **liveness**: a temporary is live after a line if some later line reads it
before any line writes it again. The table `live` has a row for every line of code and a
column for every temporary. The run walks the code backwards and marks a cell "Live after
this line"; `def`, `use` and `both` say what the line does with the temporary.

Then the same code is allocated twice, into the `registers` shown beside the picture.

**Linear scan** reduces each temporary to one **interval**, from the first line that
mentions it to the last. It takes the intervals in order of their start and keeps a list
`active` of those that hold a register now. An interval whose end has passed gives its
register back. If a new interval finds every register taken, something is spilled: the new
interval or the active one that ends last, whichever ends later.

**Graph colouring** builds the **interference graph**: one node per temporary and an edge
between two that are live at the same time. Giving each node one of `k` colours so that
neighbours differ is exactly giving each temporary one of `k` registers. The method on
screen first *simplifies*: it removes a node with fewer than `k` neighbours and pushes it on
the `stack`, since whatever its neighbours get, a colour will be left for it. The number in
each node is its count of remaining neighbours. If every node left has `k` or more, it
removes the one with the most anyway and hopes. Then it *selects*: nodes come back off the
stack and take the lowest register no neighbour holds. A node that finds none is spilled.

The row `linear scan` and the row `colouring` of the table `registers` show the two results
side by side; `mem` means spilled.

Both algorithms are the real ones, run on seven lines of straight-line code written for
this page. What a compiler adds is everything around them: branches and loops, registers
reserved by the calling convention, and code to load and store the spilled values.

## Why it works

Linear scan never gives one register to two intervals that overlap, because a register is
handed out only when it is free and returned only when its interval has ended. Colouring is
safe for the same reason one level up: an edge means "live together", and select never
gives neighbours the same register. Simplify is sound because a node with fewer than `k`
neighbours cannot be blocked by them.

- **fits**: six temporaries, three registers. At most three intervals are open at once, so
  linear scan never runs out. In the graph, every node can be removed with fewer than
  three neighbours left, and all are coloured.
- **one-spill**: the same code with two registers. `a`, `b` and `c` are all live after
  line 3. Linear scan spills `c`, the one that ends last. Colouring finds the triangle
  `a`-`b`-`c`, removes `b` in hope, and has to spill it. One spill each, but not the same
  temporary.
- **gap-in-an-interval**: `a` is read on line 2 and not needed again until it is assigned
  afresh on line 5. Its interval covers lines 1 to 6, and the cells marked "In the
  interval, not live" are wasted. When `c` starts on line 3 the intervals of `a` and `b` hold
  both registers, and linear scan spills `a`, the one that ends last. The interference graph has only two edges, because during the gap `a`
  interferes with nothing, and two registers are enough.
- **one-register**: with `k = 1`, any two temporaries that are live together cannot both
  have the register. Both methods keep `a`, `d`, `e` and `f`, which are live one after
  another, and spill `b` and `c`.

## Cost

Liveness of straight-line code is one backward pass. Linear scan sorts `n` intervals and
then handles each once against a list of at most `k` active ones: O(n log n). Building the
interference graph can take O(n²) edges; simplify and select then touch each edge a
constant number of times. Deciding whether `k` colours suffice is NP-complete for general
graphs, which is why colouring allocators use a heuristic and accept an occasional
unnecessary spill.

## Pitfalls

- **A spill is not free of registers.** A spilled value still needs a register for the
  instant it is loaded or stored. Real allocators reserve scratch registers or rewrite the
  code and allocate again.
- **Which temporary to spill matters more than how many.** Spilling one that is used inside
  a hot loop costs far more than one used once. Neither method here looks at use counts.
- **One interval per temporary is coarse.** The gap in **gap-in-an-interval** is the
  simplest case; with branches and loops, intervals have many holes. Linear scan variants
  split intervals at the holes to win the precision back.
- **"Hope" can fail in both directions.** A node with `k` or more neighbours may still be
  colourable if some neighbours share a colour; removing it optimistically finds that
  out. The original, pessimistic version spilled it at once.
- **This is a model.** There are no branches, no calls that clobber registers, no moves to
  coalesce and no values of different sizes.

## In practice

Colouring allocators go back to Chaitin's work around 1981, and the optimistic variant
shown here to Briggs, Cooper and Torczon. They give dense code and are used where compile
time is affordable. Linear scan, published by Poletto and Sarkar in 1999, was designed for
just-in-time compilers, where a fast decent answer beats a slow good one. Many production
compilers now use a greedy descendant of linear scan with interval splitting.
[Graph colouring](../../graphs/graph-colouring/) is the underlying problem, with the same
greedy idea and the same hardness. Liveness itself is a
[dataflow analysis](../../developer-tools/dataflow-analysis/) run backwards, and code in
[SSA form](../../developer-tools/ssa-construction/) has interference graphs that are
especially easy to colour, which is one more reason compilers convert to it first.
