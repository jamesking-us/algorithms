## The idea

The **generational hypothesis** says that most objects die young: temporary strings, iterators and
intermediate results become garbage within moments, while the few objects that survive a while tend to
live a long time. A **generational collector** exploits this by splitting the heap:

- New objects are allocated in a small **nursery**, the top row of the `young generation` table. When
  it is full, a **minor collection** runs.
- A minor collection traces only the young objects. Those it reaches are copied into the **survivor**
  row; everything else in the nursery is freed in one go, without looking at it.
- An object that survives a second minor collection is **promoted** into the `old generation`, which
  minor collections never trace.

The `heap` graph shows every object and the pointers between them, with `roots` standing for the
program's variables. Objects are marked young, reached in the current collection, old, or freed.

Not tracing the old generation raises a problem: an old object may point to a young one, and that young
object must survive even if nothing else leads to it. So every pointer store goes through a **write
barrier**: when the program makes an old object point to a young one, the barrier adds the old object to
the `remembered set`, and a minor collection treats the remembered objects as extra roots.

The tracing, promotion, barrier and remembered set work as in real collectors. Copying is shown by
moving names between rows; there are no addresses or forwarding pointers (the **Copying collector
(Cheney)** topic shows those), and the old generation is never collected here, though a real system
runs an occasional full collection for it.

## Why it works

A minor collection costs time in proportion to what **survives**, not to what was allocated. If most
objects are dead, the collector touches very few and frees a whole nursery at once.

- **remembered-set**: O survives two collections and is promoted. The program then allocates Y and makes
  O point to it; the barrier puts O in the remembered set. At the next collection nothing but O leads to
  Y, and O is not traced, but the collector scans O's pointers as if O were a root and Y survives.
- **die-young**: A is kept by a root and twelve other objects are allocated and dropped. Each full
  nursery triggers a collection that reaches one object (A, until it is promoted) and frees the rest.
- **promotion**: a list A, B, C hangs off a root while short-lived objects come and go. The list is
  reached at every collection, moves to the survivor row, and at the next collection all three are
  promoted: 3 old objects after 3 collections.
- **no-barrier**: the same program as **remembered-set** with the barrier turned off. Storing the pointer
  from O to Y records nothing, the collection cannot find Y, and Y is freed while O still points to it:
  the edge is marked, and the program would later read freed memory.

## Cost

A minor collection is O(live young objects + remembered set). With a nursery that fits in cache and a
high death rate, it takes microseconds, and allocation is just bumping a pointer through the nursery.
The price is paid elsewhere:

- every pointer store runs the barrier, a few instructions, on every write in the program;
- survivors are copied once or twice before promotion;
- the old generation still fills up, with objects that died after promotion, and needs an occasional
  **major** collection of the whole heap, which is far slower.

## Pitfalls

- **A missing barrier is a silent bug** (**no-barrier**): nothing goes wrong until the freed memory is
  reused. Every store into an object, including from compiled code and native libraries, must use it.
- **The hypothesis can fail.** A program whose objects mostly survive (a large cache being filled) gets
  all the copying and none of the savings.
- **Premature promotion.** An object that happens to be alive at two collections is promoted and then
  dies; such garbage piles up in the old generation until a major collection. Real collectors tune the
  number of collections before promotion; this one always uses two.
- **The remembered set is conservative.** An old object stays remembered while it points to any young
  object, and a dead old object can keep young ones alive until the next major collection.
- **This is a model.** Real collectors record dirty regions of memory ("cards") rather than single
  objects, run the collection in parallel, and size the generations adaptively.

## In practice

Generational collection was proposed by Lieberman and Hewitt and by Ungar in the early 1980s, and it is
the default design in the runtimes of most managed languages and in many scripting language
implementations. Nurseries are usually collected by copying (see **Copying collector (Cheney)**), old
generations by **Mark and sweep** or mark-compact, often concurrently with the program, in which case the
**Tri-colour incremental marking** invariant and its own write barrier come in as well.
