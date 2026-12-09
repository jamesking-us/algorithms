## The idea

A program allocates objects on a heap and links them with pointers. It can only ever use the
objects it can reach by following pointers from its **roots**: local variables on the stack and
global variables. Everything else is **garbage**, and a garbage collector's job is to find it
and hand the space back. Mark and sweep, McCarthy's collector for Lisp (1960), does it in two
passes.

The graph is the heap. The nodes on the left (`stack`, `globals`, `r0`) are the roots; the
others are objects, numbered in address order row by row, so `A` has the lowest address.

- **Mark.** Every object has a **mark bit**, clear at the start. Set the bit of each object a
  root points to and push it on the `mark stack`. Then pop an object, follow its pointers, and
  set the bit of (and push) every object they reach whose bit is still clear. An object on the
  stack has its bit set but its pointers not yet followed; once popped and traced it is
  **Marked**. When the stack is empty, the marked objects are exactly the reachable ones.
- **Sweep.** Walk the whole heap in address order. A marked object survives, and its bit is
  cleared ready for the next collection (the caption says "Clear A"). An unmarked object is
  garbage: it goes on the `free list`, from which the allocator will hand out space.

`live` and `freed` give the totals.

## Why it works

The invariant of the mark phase is that every object pointed to by a traced (popped) object is
marked. It holds when the stack is empty because each object is traced once, after it is
pushed, and tracing marks all its targets. So marking is a graph search from the roots, and it
reaches everything reachable and nothing else. The mark bit is set when an object is first
pushed, so an object reached along many pointers is pushed once, and a cycle ends the search
instead of looping it. **Everything live** shows this: there are sixteen pointers between ten objects and many
cycles, each object is pushed exactly once, and the free list stays empty.

Reachability runs along pointers, not against them. In **List from the middle**, `A` to `E`
point, through one another, to the live part of the list, but nothing live points back to
them, so they are garbage. In **Typical**, `I` points to the live object `H` and is still
freed, and the cycle `D`, `E` is freed although each of them is pointed to, the case that
defeats reference counting.

## Cost

Marking costs O(L + P) for L live objects and P pointers inside them: garbage is never
touched. Sweeping costs O(H) for a heap of H objects, live or dead, because it visits every
address. The mark stack can grow as large as the number of live objects; in **Wide fan-out**
one object pushes eight at once. A collection is one pause during which the program cannot
run ("stop the world"), and the pause grows with the heap.

## Pitfalls

- **Missing a root.** A pointer held only in a register or a stack slot the collector does not
  know about leaves its object unmarked, and the object is freed while in use. Collectors for
  C, such as Boehm's, scan the stack conservatively and treat anything that looks like a pointer
  as one.
- **A recursive mark.** Marking by recursion is natural but can overflow the machine stack on a
  long list. Use an explicit stack, as here, or pointer reversal (Deutsch-Schorr-Waite), which
  needs no extra space at all.
- **Forgetting to clear the mark bits.** If the sweep does not clear them, the next collection
  starts with every survivor already marked and frees nothing it should.
- **Fragmentation.** Freed objects stay where they were. The free list holds scattered holes, and
  a large allocation can fail although enough space is free in total; see free-list allocation.

## In practice

Mark and sweep, often with a compaction step to fight fragmentation, is the basis of most
tracing collectors. CPython runs a mark-style cycle detector on top of reference counting to
reclaim exactly the cycles counts cannot. Go's collector is a concurrent mark and sweep that
never moves objects; the JVM and .NET mark the old generation and then sweep or compact it. Real
sweeps are lazy: they free a page's garbage only when the allocator next needs that page, and
mark bits live in a separate bitmap so that marking does not write to every object.
