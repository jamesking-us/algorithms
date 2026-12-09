"""Free-list allocation: the free blocks of a heap are kept in a list in address order. A request
takes the first block big enough (first fit), the smallest (best fit) or the largest (worst fit)
and splits off what it needs; a freed block is merged with free neighbours."""

from algoviz import Tracer


class FreeListAllocator:
    def __init__(self, t: Tracer, size: int, fit: str) -> None:
        self.t = t
        self.fit = fit
        # The first unit of every block is its header and holds the block's size.
        self.memory = t.array("memory", [size] + [0] * (size - 1))
        self.blocks = t.nodes("free list", "list")
        self.start: dict[int, int] = {}  # node id -> address of the free block it stands for
        self.allocated: dict[str, list[int]] = {}  # name -> [address, size]
        self.head = self.new_free_block(0, size)
        self.blocks.pointer("head", self.head)
        self.show_free_space()

    def new_free_block(self, address: int, size: int):
        node = self.blocks.create(size)
        node.note(f"@{address}")
        self.start[node.id] = address
        return node

    def malloc(self, name: str, size: int) -> int:
        """Reserve `size` units for `name`. Return the address, or -1 if no free block is big enough."""
        prev = None
        node = self.head
        chosen = None
        chosen_prev = None
        while node is not None:
            self.blocks.pointer("cur", node)
            block = node.value
            if block >= size:
                if self.fit == "first":
                    chosen, chosen_prev = node, prev
                    break
                if chosen is None or (self.fit == "best" and block < chosen.peek()) or (self.fit == "worst" and block > chosen.peek()):
                    chosen, chosen_prev = node, prev
                    self.blocks.pointer("choice", chosen)
            prev = node
            node = node.next
        if self.head is not None:
            self.blocks.drop("cur")
        if chosen is not None and self.fit != "first":
            self.blocks.drop("choice")
        if chosen is None:
            self.t.note(f"No free block holds {size} units, although {self.total_free()} units are free: {name} fails")
            return -1

        address = self.start[chosen.id]
        left = chosen.peek() - size
        if left == 0:
            # An exact fit: the whole block leaves the free list.
            if chosen_prev is None:
                self.head = chosen.next
                self.blocks.pointer("head", self.head)
            else:
                chosen_prev.next = chosen.next
            self.blocks.free(chosen)
        else:
            # Split: the front is handed out and the rest stays free.
            chosen.value = left
            self.start[chosen.id] = address + size
            chosen.note(f"@{address + size}")
            self.memory.set(address + size, left)
        self.memory.set(address, size)
        self.memory.range(name, address, address + size - 1)
        self.allocated[name] = [address, size]
        self.show_free_space()
        return address

    def free(self, name: str) -> None:
        """Return `name`'s block to the free list, merging it with a free block on either side.
        A name that holds no block (its malloc failed) is ignored."""
        if name not in self.allocated:
            return
        address, size = self.allocated.pop(name)
        self.memory.range(name, 1, 0)
        # Find its place in address order: after prev, before node.
        prev = None
        node = self.head
        while node is not None and self.start[node.id] < address:
            self.blocks.pointer("cur", node)
            prev = node
            node = node.next
        if prev is not None:
            self.blocks.drop("cur")
        block = self.new_free_block(address, size)
        block.next = node
        if prev is None:
            self.head = block
            self.blocks.pointer("head", self.head)
        else:
            prev.next = block

        if node is not None and address + size == self.start[node.id]:
            # The block after is free too: absorb it.
            following = node.value
            block.value = size + following
            self.memory.set(address, size + following)
            self.memory.set(address + size, 0)  # its header is now ordinary space
            block.next = node.next
            self.blocks.free(node)
        if prev is not None and self.start[prev.id] + prev.peek() == address:
            # The block before is free too: it absorbs this one.
            preceding = prev.value
            merged = preceding + block.peek()
            prev.value = merged
            self.memory.set(self.start[prev.id], merged)
            self.memory.set(address, 0)
            prev.next = block.next
            self.blocks.free(block)
        self.show_free_space()

    def total_free(self) -> int:
        total = 0
        node = self.head
        while node is not None:
            total += node.peek()
            node = node.next
        return total

    def largest_free(self) -> int:
        largest = 0
        node = self.head
        while node is not None:
            largest = max(largest, node.peek())
            node = node.next
        return largest

    def show_free_space(self) -> None:
        """Fragmentation at a glance: all the free space, and the most of it one request can get."""
        self.t.set("total free", self.total_free())
        self.t.set("largest free block", self.largest_free())

    def free_blocks(self) -> list[list[int]]:
        """[address, size] of every free block, in list order. Untraced."""
        blocks = []
        node = self.head
        while node is not None:
            blocks.append([self.start[node.id], node.peek()])
            node = node.next
        return blocks


def run(input: dict, t: Tracer) -> None:
    allocator = FreeListAllocator(t, input["size"], input["fit"])
    for request in input["requests"]:
        if request[0] == "malloc":
            allocator.malloc(request[1], request[2])
        elif request[0] == "free":
            allocator.free(request[1])
