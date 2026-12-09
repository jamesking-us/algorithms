## The idea

A mark and sweep collector stops the program for the whole of marking. An **incremental**
collector marks a little at a time and lets the program, the **mutator**, run in between. To
know where it is, it gives every object one of three colours (Dijkstra, Lamport and others,
1978):

- **White**: not reached yet. Uncoloured nodes in the picture are white. At the end, white
  means garbage.
- **Grey**: reached, but its fields have not been scanned yet. Grey objects wait in the `grey
  worklist`.
- **Black**: reached, and every field scanned. The collector never looks at it again.

Marking starts by greying what the roots (`x`) point to. Each `collector` step takes grey
objects from the worklist, greys their white children and turns them black. When no grey object
is left, the sweep frees every white object and turns the black ones white for next time.
Between steps the `mutator` changes fields.

## Why it works

Without writes, the collector keeps the **tri-colour invariant**: no black object points to a
white one. Scanning an object greys all its children before it turns black, so it holds after
every step, and when nothing is grey every object reachable from the roots is black. That is
the run in **Incremental**: `G` is never reached and is freed.

The mutator can break the invariant. In **Lost object**, after the first step `A` is black and
`B` grey, with `B.right` pointing to white `D`. The program copies the pointer into
`A.right` and then clears `B.right`. Now `D` is reachable only from black `A`, which will not be
scanned again, so `D` stays white and is freed while `A` still points to it. The program is left
with a dangling pointer, and `E`, which hangs below `D`, is lost with it. A **write barrier**, a
little code the compiler adds to every pointer store, prevents this:

- An **insertion barrier** (Dijkstra) greys the object a pointer is written to. In **Insertion
  barrier**, `D` turns grey the moment `A.right = D` runs, so the invariant never breaks.
- A **deletion barrier** (Yuasa) greys the object a pointer is about to be overwritten from. In
  **Deletion barrier**, `D` turns grey when `B.right = null` removes the old pointer. The
  invariant is broken for a moment, but every object reachable when marking began is still
  marked: a **snapshot at the beginning**.

Both inputs also show **floating garbage**: `A.right = D` cut `C` loose, but `C` was already
grey, so it and `F` survive this collection and are freed by the next.

## Cost

The total marking work is the same as for a stop-the-world collector, O(L + P) for L live
objects and P pointers, plus a small cost on every pointer store for the barrier, W in total.
What changes is the pause: each increment is short, so the program never stops for long. The
collector must also finish before the program runs out of memory, so it has to mark faster
than the mutator allocates.

## Pitfalls

- **No barrier, or a barrier on only some writes.** A single store that bypasses it can free a
  live object, and the crash comes much later, far from the cause.
- **Roots change too.** This version keeps the roots fixed. Real programs write to stack
  variables constantly, which are not usually behind a barrier, so collectors rescan the stacks
  at the end of marking or, like Go, combine both barriers so that no rescan is needed.
- **New objects.** An object allocated during marking must be coloured black (or grey), or the
  sweep would free it at once.
- **Floating garbage** is safe but means memory is reclaimed one cycle later.

## In practice

Go's collector is a concurrent tri-colour mark and sweep with a hybrid of the insertion and
deletion barriers. The JVM's G1 marks concurrently behind a snapshot-at-the-beginning
(deletion) barrier, and V8 marks concurrently and incrementally behind an insertion barrier.
Lua and Ruby have incremental tri-colour collectors as well.
