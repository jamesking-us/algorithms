"""Slab allocator: memory for small objects of a few fixed sizes. Each size has a cache, and a
cache takes whole pages, called slabs, each cut into equal slots for its objects. A cache keeps its
slabs on three lists: full, partial and empty. An allocation uses a partial slab first, then an
empty one, and only then takes a new page; a free can move a slab from full to partial or from
partial to empty. Empty slabs stay with their cache, ready for reuse, until a reclaim gives their
pages back."""

from algoviz import Tracer

FULL, PARTIAL, EMPTY = range(3)  # the lists of each cache
SIZE = 0  # column 0 of the pages table shows which cache owns the page


class Slab:
    def __init__(self, page: int, slots: int) -> None:
        self.page = page
        self.objects: list[str | None] = [None] * slots  # the object in each slot


class SlabAllocator:
    def __init__(self, sizes: list[int], page_size: int, pages: int, t: Tracer) -> None:
        self.sizes = sizes
        self.page_size = page_size
        self.t = t
        # One row of buckets per kind of list, with a bucket for each cache.
        sizes_shown = [str(size) for size in sizes]
        self.views = [t.buckets(f"{kind} slabs", len(sizes), sizes_shown) for kind in ("full", "partial", "empty")]
        most = page_size // sizes[0]
        self.pages = t.table("pages", [f"page {p}" for p in range(pages)], ["size"] + [str(s) for s in range(most)])
        self.lists: list[list[list[Slab]]] = [[[], [], []] for _ in sizes]  # cache -> list -> slabs, as on screen
        self.owner: list[int] = [-1] * pages  # the cache that owns each page, -1 if it is free
        self.where: dict[str, tuple[Slab, int, int]] = {}  # object -> (slab, slot, cache)

    def move(self, slab: Slab, cache: int, source: int, target: int) -> None:
        """Move a slab from one of its cache's lists to the end of another."""
        index = self.lists[cache][source].index(slab)
        self.lists[cache][source].pop(index)
        self.views[source].remove(cache, index)
        self.lists[cache][target].append(slab)
        self.views[target].put(cache, slab.page, self.in_use(slab), label=f"p{slab.page}")

    def in_use(self, slab: Slab) -> int:
        return sum(1 for name in slab.objects if name is not None)

    def show_count(self, slab: Slab, cache: int, kind: int) -> None:
        """Update the count of objects in use shown beside a slab on its list."""
        index = self.lists[cache][kind].index(slab)
        self.views[kind].set_value(cache, index, self.in_use(slab))

    def new_slab(self, cache: int) -> Slab | None:
        """Take the lowest free page and cut it into slots for the cache's objects."""
        page = -1
        for p in range(len(self.owner)):
            if self.owner[p] < 0:
                page = p
                break
        if page < 0:
            return None
        self.owner[page] = cache
        slab = Slab(page, self.page_size // self.sizes[cache])
        self.pages.set(page, SIZE, self.sizes[cache])
        for slot in range(len(slab.objects)):
            self.pages.mark(page, slot + 1, "frontier")  # a free slot
        self.lists[cache][EMPTY].append(slab)
        self.views[EMPTY].put(cache, page, 0, label=f"p{page}")
        return slab

    def alloc(self, name: str, size: int) -> bool:
        """Place an object of `size` bytes in the smallest cache that fits it."""
        cache = 0
        while cache < len(self.sizes) and self.sizes[cache] < size:
            cache += 1
        if cache == len(self.sizes):
            self.t.note(f"No cache holds objects of {size} bytes: {name} fails")
            return False
        self.t.set("cache", self.sizes[cache])
        self.views[PARTIAL].probe(cache)
        if self.lists[cache][PARTIAL]:
            slab = self.lists[cache][PARTIAL][0]
        else:
            self.views[EMPTY].probe(cache)
            if not self.lists[cache][EMPTY]:
                if self.new_slab(cache) is None:
                    self.t.note(f"Every page belongs to a slab and the {self.sizes[cache]}-byte cache has no free slot: {name} fails")
                    return False
            slab = self.lists[cache][EMPTY][0]
            self.move(slab, cache, EMPTY, PARTIAL)
        slot = slab.objects.index(None)
        slab.objects[slot] = name
        self.pages.set_text(slab.page, slot + 1, name)
        self.pages.mark(slab.page, slot + 1, "done")
        self.where[name] = (slab, slot, cache)
        if None not in slab.objects:
            self.move(slab, cache, PARTIAL, FULL)
        else:
            self.show_count(slab, cache, PARTIAL)
        return True

    def free(self, name: str) -> None:
        """Give an object's slot back to its slab. A name that holds no object is ignored."""
        if name not in self.where:
            return
        slab, slot, cache = self.where.pop(name)
        was_full = None not in slab.objects
        slab.objects[slot] = None
        self.pages.clear(slab.page, slot + 1)
        self.pages.mark(slab.page, slot + 1, "frontier")
        if was_full:
            self.move(slab, cache, FULL, PARTIAL)
        if self.in_use(slab) == 0:
            self.move(slab, cache, PARTIAL, EMPTY)
        elif not was_full:
            self.show_count(slab, cache, PARTIAL)

    def reclaim(self) -> int:
        """Give the pages of every empty slab back. Return how many were freed."""
        freed = 0
        for cache in range(len(self.sizes)):
            self.views[EMPTY].probe(cache)
            while self.lists[cache][EMPTY]:
                slab = self.lists[cache][EMPTY].pop(0)
                self.views[EMPTY].remove(cache, 0)
                self.pages.clear(slab.page, SIZE)
                for slot in range(len(slab.objects)):
                    self.pages.mark(slab.page, slot + 1, "idle")
                self.owner[slab.page] = -1
                freed += 1
        self.t.note(f"Reclaim: {freed} empty slabs give their pages back")
        return freed


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Free slot")
    t.legend("done", "In use")
    allocator = SlabAllocator(input["sizes"], input["page_size"], input["pages"], t)
    for op in input["ops"]:
        if op[0] == "alloc":
            allocator.alloc(op[1], op[2])
        elif op[0] == "free":
            allocator.free(op[1])
        else:
            allocator.reclaim()
