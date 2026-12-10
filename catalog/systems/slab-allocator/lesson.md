## The idea

An operating system kernel allocates and frees enormous numbers of small objects of a few fixed
kinds: process descriptors, file handles, network buffers, directory entries. A general-purpose
allocator handles every size and pays for it in search time and fragmentation. The **slab
allocator** (Bonwick, for SunOS, 1994) exploits the fixed sizes instead.

Each object size has a **cache**. A cache takes whole pages from the page allocator, and each such
page, called a **slab**, is cut into equal **slots** for that size. Here pages are 128 bytes and
the caches hold 32-byte and 64-byte objects, so a slab has four or two slots. A request goes to
the smallest cache whose objects are big enough. Each cache keeps its slabs on three lists:

- **full**: every slot in use;
- **partial**: some slots in use;
- **empty**: no slot in use.

The lists are drawn as three rows of buckets, `full slabs`, `partial slabs` and `empty slabs`,
with one bucket per cache, labelled by its object size. Each entry in a bucket is a page, such as
`p2`, with the number of its slots in use. The `pages` table has a row
per page: the `size` column names the cache that owns it, and the slots show the objects stored,
marked **In use**, or **Free slot**. The `cache` variable names the cache serving the current
request.

An allocation looks for a **partial** slab first and takes its first free slot; if there is none
it uses an **empty** slab; only if there is none of those either does it take a fresh page and
cut it into slots. As slots fill and empty, slabs move between the lists. A freed slab does not go
back to the page allocator at once: it stays on its cache's empty list, ready for the next
allocation, until a **reclaim** gives the pages of all empty slabs back, as a kernel does when
memory runs short.

## Why it works

Because every slot in a slab has the same size, finding space is O(1): any free slot fits, and
there is no searching for a block of the right size and no splitting. There is also no external
fragmentation **within** a cache: a freed slot is exactly the right size for the next object of
that kind. Preferring partial slabs packs objects into as few slabs as possible, so other slabs
can drain completely and become free pages. Keeping empty slabs avoids handing a page back and
asking for it again a moment later, the common pattern when objects are created and destroyed in
bursts.

- **partial-first**: the 32-byte cache fills page 0 with A to D and puts E and F on page 1, and
  the 64-byte cache takes page 2 for X. E and F are freed, so page 1 moves to the empty list, and
  B is freed, so page 0 moves from full to partial. G goes into B's old slot on the partial page
  0, which becomes full again, and H then reuses the empty page 1. Y, 48 bytes, goes into page 2's
  second 64-byte slot. Three of the five pages are used, and no request needed a new page after
  the first ones.
- **reclaim**: five 32-byte objects fill page 0 and start page 1, and a 64-byte object takes page
  2. All are freed, in a scattered order: slabs move from full to partial to empty, and the
  `pages` table shows all slots free, but all three pages still belong to their caches. The
  reclaim gives the three pages back, and the next allocation, F, cuts page 0 into fresh slots.
- **empty-slabs-hold-pages**: four 60-byte objects take both slots of pages 0 and 1 in the 64-byte
  cache and are all freed, leaving two empty slabs. Four 32-byte objects then fill page 2. The
  fifth, I, needs a new page, but the only free memory is held by the empty 64-byte slabs, which
  the 32-byte cache cannot use: the allocation fails. After a reclaim gives those pages back, the
  retry succeeds.

## Cost

Allocation and free are O(1) apart from moving a slab between lists, itself O(1) with linked
lists. Each slab wastes the space left over when the page size is not a multiple of the object
size (internal fragmentation), plus, for objects not exactly a cache size, the difference: a
48-byte object in a 64-byte slot wastes 16 bytes. Memory held by empty slabs, and free slots in
partial slabs, is unavailable to other caches until it drains and is reclaimed, as
**empty-slabs-hold-pages** shows.

## Pitfalls

- **Caches do not share memory.** A cache's free slots and empty slabs serve only its own size.
  Without a reclaim under memory pressure, a burst of one kind of object can leave memory stuck
  in its cache.
- **Partial slabs can stay sparse.** One long-lived object keeps a whole slab from ever being
  freed. Allocating from the fullest partial slab first reduces this.
- **Double frees and use after free corrupt state.** A slot freed twice appears twice in the free
  list. Debug modes poison freed objects and check slab metadata.
- **Size classes matter.** Too few caches waste space inside slots; too many spread objects thin
  over many partial slabs.

## In practice

Slab allocation is the standard kernel object allocator. Linux has had three versions (SLAB,
SLOB and SLUB, now the only one), with caches visible in `/proc/slabinfo` for objects such as
`dentry`, `inode_cache` and `kmalloc-64`, and a shrinker that reclaims empty slabs under memory
pressure. Bonwick's design also caches **constructed** objects, so that initialisation is skipped
when a slot is reused, and adds per-CPU magazines so most allocations take no lock. The same
ideas appear in user space as the size-class arenas of jemalloc, tcmalloc and mimalloc, and in
object pools in games and network servers.
