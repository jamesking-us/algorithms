## The idea

A copying collector splits the heap into two halves, **from-space** and **to-space**, and lets
the program allocate in only one of them. When that half fills up, the collector copies every
reachable object into the other half and simply forgets the first: whatever was not copied was
garbage, and none of it has to be visited to be freed. The two halves then swap roles.
Cheney's version (1970) needs no stack and no recursion, only two pointers into to-space.

The bars are words of memory, numbered by address. An object is a **header** word holding its
number of pointer fields, followed by the fields; a field holds the address of another object
or -1 for null. The named ranges under `from-space` are the objects before the collection.
`roots` holds the addresses the program's variables hold.

- **Copy the roots.** For each root, copy its object to the next free place in to-space (`free`
  moves on) and overwrite the old header with the new address: a **forwarding address**. Point
  the root at the copy.
- **Scan.** `scan` starts at the beginning of to-space. The copies between `scan` and `free`
  still hold from-space addresses in their fields. For each field, **forward** it: if the
  object there has a forwarding address, use it; otherwise copy the object now and use the
  copy's address. Then move `scan` past the object. When `scan` catches up with `free`, every
  reachable object has been copied and every pointer updated.

The colours are the three states of the scan: copied but not scanned, copied and scanned, and
the forwarding address left behind in from-space.

## Why it works

Between `scan` and `free` lies a queue of objects waiting to be scanned, kept in to-space
itself: Cheney's algorithm is a breadth-first search whose queue costs no extra memory. The
invariant is that every object before `scan` points only into to-space and every object that
has been reached has been copied exactly once. The forwarding address is what makes "exactly
once" true. In **Shared and cycle**, `C` is pointed to by a root and by `B`, and `A`, `B` and
`C` form a cycle; the first visit to an object copies it, and every later one finds the
forwarding address and only reads it.

Because objects are copied in breadth-first order they end up packed together, with no gaps.
In **Tree**, garbage (`X`, `Y`, `Z`) sits between the live objects in from-space, but in
to-space `A`, `B`, `C` and `D` are side by side. In **List in reverse** the list is laid out
backwards, tail first, and comes out of the copy in list order, which is better for the cache
when the program walks it.

## Cost

The work is proportional to the live data, O(L) words, and does not depend on the size of the
heap or on how much garbage there is. In **Mostly garbage** three words of fifteen are copied
and the rest is never looked at. Allocation afterwards is a pointer increment, the cheapest
possible. The price is space: only half the memory is usable at any time, and every live object
is copied on every collection, so large, long-lived objects are expensive to keep.

## Pitfalls

- **Losing the forwarding address.** Without it a shared object is copied twice and the program
  sees two diverging copies; a cycle would be copied for ever.
- **Telling a forwarding address from a header.** Real collectors set a tag bit in the header
  word, or compare the address against to-space's bounds. This version keeps the tag beside the
  word; the colour of the header shows it.
- **Pointers the collector cannot update.** Every pointer to a moved object must change, so a
  copying collector needs precise knowledge of where pointers are. That rules it out for C,
  and native code that holds an object's address must pin it so it is not moved.
- **To-space running out.** It cannot, as long as it is as large as from-space, since at most
  everything is live. Collectors that copy into smaller spaces need a fallback.

## In practice

Copying is how most generational collectors handle the young generation, where nearly every
object is garbage by the first collection and copying the few survivors is almost free: the
HotSpot JVM's eden and survivor spaces, .NET's generation 0, V8's scavenger for new objects, and
the minor collections of OCaml and GHC Haskell all work like this. Older objects are moved to
a region collected less often, usually by mark and sweep with compaction.
