"""Buddy allocator: a heap of 2^k units is handed out in blocks whose sizes are powers of two. A
request is rounded up to a power of two, and a larger free block is split in halves, called
buddies, until one half is the right size. When a block is freed and its buddy is free and whole,
the two merge back into the block they were split from."""

from algoviz import TracedNode, Tracer


class BuddyAllocator:
    def __init__(self, t: Tracer, size: int) -> None:
        self.t = t
        self.top = 0  # the heap is one block of 2^top units
        while (1 << self.top) < size:
            self.top += 1
        # The first unit of every block, free or allocated, holds the block's size.
        self.memory = t.array("memory", [size] + [0] * (size - 1))
        self.tree = t.nodes("blocks", "tree")
        self.free_lists = t.buckets("free lists", self.top + 1)  # list k holds the free blocks of 2^k units
        self.blocks: dict[tuple[int, int], TracedNode] = {}  # (address, order) -> the block's node
        self.allocated: dict[str, list[int]] = {}  # name -> [address, order, units asked for]
        self.wasted = 0
        root = self.new_block(0, self.top)
        self.tree.pointer("root", root)
        self.free_lists.put(self.top, 0, label="@0")

    def new_block(self, address: int, order: int) -> TracedNode:
        node = self.tree.create(1 << order)
        node.note(f"@{address}")
        self.blocks[(address, order)] = node
        return node

    def malloc(self, name: str, units: int) -> int:
        """Give `name` a block of at least `units` units. Return its address, or -1."""
        order = 0
        while (1 << order) < units:
            order += 1
        k = order
        while k <= self.top:
            self.free_lists.probe(k)
            if self.free_lists.size(k) > 0:
                break
            k += 1  # nothing free of this size: look at the next size up
        if k > self.top:
            self.t.note(f"No free block has {1 << order} or more units: {name} fails")
            return -1

        address = self.free_lists.key(k, 0)
        self.free_lists.remove(k, 0)
        while k > order:
            # Split: keep the lower half and put its buddy, the upper half, on the free list.
            k -= 1
            buddy = address + (1 << k)
            parent = self.blocks[(address, k + 1)]
            parent.mark("visited")
            parent.left = self.new_block(address, k)
            parent.right = self.new_block(buddy, k)
            self.memory.set(address, 1 << k)
            self.memory.set(buddy, 1 << k)
            self.free_lists.put(k, buddy, label=f"@{buddy}")
        self.blocks[(address, order)].mark("done")
        self.memory.range(name, address, address + (1 << order) - 1)
        self.allocated[name] = [address, order, units]
        self.wasted += (1 << order) - units
        self.t.set("wasted inside blocks", self.wasted)
        return address

    def free(self, name: str) -> None:
        """Return `name`'s block, merging it with its buddy for as long as the buddy is free.
        A name that holds no block is ignored."""
        if name not in self.allocated:
            return
        address, order, units = self.allocated.pop(name)
        self.wasted -= (1 << order) - units
        self.t.set("wasted inside blocks", self.wasted)
        self.memory.range(name, 1, 0)
        self.blocks[(address, order)].mark("idle")
        while order < self.top:
            buddy = address ^ (1 << order)  # the other half of the block this one was split from
            self.free_lists.probe(order)
            found = -1
            for i in range(self.free_lists.size(order)):
                if self.free_lists.key(order, i) == buddy:
                    found = i
                    break
            if found < 0:
                break  # the buddy is in use, or split: no merge
            self.free_lists.remove(order, found)
            low = min(address, buddy)
            self.memory.set(max(address, buddy), 0)  # the upper half's header becomes ordinary space
            self.memory.set(low, 1 << (order + 1))
            self.tree.free(self.blocks.pop((low, order)))
            self.tree.free(self.blocks.pop((low + (1 << order), order)))
            self.blocks[(low, order + 1)].mark("idle")
            address = low
            order += 1
        self.free_lists.put(order, address, label=f"@{address}")


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Allocated")
    t.legend("visited", "Split")
    allocator = BuddyAllocator(t, input["size"])
    for request in input["requests"]:
        if request[0] == "malloc":
            allocator.malloc(request[1], request[2])
        elif request[0] == "free":
            allocator.free(request[1])
