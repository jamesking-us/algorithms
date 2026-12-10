"""An XOR linked list: a doubly linked list in which each node keeps one link, the address of
the node before it xor the address of the node after it."""

from algoviz import Tracer

VALUE = 0  # the rows of the memory table
LINK = 1
NULL = 0  # the address of no node


def binary(x: int, width: int) -> str:
    """x written in `width` binary digits."""
    digits = ""
    for k in range(width - 1, -1, -1):
        digits += "1" if (x >> k) & 1 == 1 else "0"
    return digits


class XorLinkedList:
    """A list of integers stored in a small memory of numbered cells.

    The node at address a keeps its value in memory[value][a] and, in memory[link][a],
    prev xor next: the addresses of its two neighbours combined into one number. Address 0
    means no node, so the ends of the list keep the address of their only neighbour.
    """

    def __init__(self, t: Tracer, capacity: int, addresses: list[int]) -> None:
        self.t = t
        self.capacity = capacity
        self.width = max(4, capacity.bit_length())
        self.memory = t.table("memory", ["value", "link"], [str(a) for a in range(1, capacity + 1)])
        self.free = list(addresses)  # the allocator hands out the first free address
        self.used = [False] * (capacity + 1)
        self.head = NULL
        self.tail = NULL
        self.count = 0
        t.legend("active", "Current node")
        t.legend("visited", "Passed")

    def _allocate(self) -> int:
        address = self.free.pop(0)
        self.used[address] = True
        return address

    def _release(self, address: int) -> None:
        self.memory.clear(VALUE, address - 1)
        self.memory.clear(LINK, address - 1)
        self.used[address] = False
        self.free.insert(0, address)

    def _show_ends(self) -> None:
        self.t.set("relink", None)
        self.t.set("head", self.head)
        self.t.set("tail", self.tail)

    def _relink(self, address: int, old: int, new: int) -> None:
        """Replace neighbour `old` by `new` in the link at `address`: link xor old xor new."""
        link = self.memory.get(LINK, address - 1)
        w = self.width
        changed = link ^ old ^ new
        self.t.set("relink", f"{binary(link, w)} xor {binary(old, w)} xor {binary(new, w)} = {binary(changed, w)}")
        self.memory.set(LINK, address - 1, changed)

    def push_front(self, value: int) -> bool:
        """Add a value before the head. Returns False if memory is full."""
        if not self.free:
            self.t.note("No free address: memory is full")
            return False
        address = self._allocate()
        self.memory.set(VALUE, address - 1, value)
        self.memory.set(LINK, address - 1, NULL ^ self.head)  # no node before it, the old head after it
        if self.head != NULL:
            self._relink(self.head, NULL, address)  # the old head's prev was 0 and is now the new node
        else:
            self.tail = address
        self.head = address
        self.count += 1
        self._show_ends()
        return True

    def push_back(self, value: int) -> bool:
        """Add a value after the tail. Returns False if memory is full."""
        if not self.free:
            self.t.note("No free address: memory is full")
            return False
        address = self._allocate()
        self.memory.set(VALUE, address - 1, value)
        self.memory.set(LINK, address - 1, self.tail ^ NULL)  # the old tail before it, no node after it
        if self.tail != NULL:
            self._relink(self.tail, NULL, address)  # the old tail's next was 0 and is now the new node
        else:
            self.head = address
        self.tail = address
        self.count += 1
        self._show_ends()
        return True

    def pop_front(self) -> int | None:
        """Remove the head and return its value, or None if the list is empty."""
        if self.head == NULL:
            self.t.note("The list is empty")
            return None
        address = self.head
        value = self.memory.get(VALUE, address - 1)
        after = self.memory.get(LINK, address - 1) ^ NULL  # the head has no node before it
        if after != NULL:
            self._relink(after, address, NULL)
        else:
            self.tail = NULL
        self.head = after
        self._release(address)
        self.count -= 1
        self._show_ends()
        return value

    def pop_back(self) -> int | None:
        """Remove the tail and return its value, or None if the list is empty."""
        if self.tail == NULL:
            self.t.note("The list is empty")
            return None
        address = self.tail
        value = self.memory.get(VALUE, address - 1)
        before = self.memory.get(LINK, address - 1) ^ NULL  # the tail has no node after it
        if before != NULL:
            self._relink(before, address, NULL)
        else:
            self.head = NULL
        self.tail = before
        self._release(address)
        self.count -= 1
        self._show_ends()
        return value

    def walk(self, prev: int, cur: int) -> list[int]:
        """The values met going from `cur` away from its neighbour `prev`, to the end of the list.

        At each node the address ahead is prev xor link: knowing where we came from cancels
        it out of the link and leaves where we go next.
        """
        values: list[int] = []
        passed: list[int] = []
        steps = 0
        while cur != NULL and steps < self.count:
            if cur > self.capacity or not self.used[cur]:
                self.t.note(f"Address {cur} holds no node: the two addresses were not neighbours")
                break
            self.t.set("prev", prev)
            self.t.set("cur", cur)
            self.memory.mark(VALUE, cur - 1, "active")
            values.append(self.memory.get(VALUE, cur - 1))
            self.t.set("values", " ".join(str(v) for v in values))
            link = self.memory.get(LINK, cur - 1)
            ahead = prev ^ link
            w = self.width
            self.t.set("next", f"prev xor link = {binary(prev, w)} xor {binary(link, w)} = {binary(ahead, w)} = {ahead}")
            self.memory.mark(VALUE, cur - 1, "visited")
            passed.append(cur)
            prev = cur
            cur = ahead
            steps += 1
        for address in passed:
            self.memory.mark(VALUE, address - 1, "idle")
        for name in ("prev", "cur", "next"):
            self.t.set(name, None)
        return values

    def forward(self) -> list[int]:
        """Head to tail: start at the head, with 0 as the node before it."""
        self.t.note("Forward: start at the head, whose previous address is 0")
        return self.walk(NULL, self.head)

    def backward(self) -> list[int]:
        """Tail to head: the same walk, started from the other end."""
        self.t.note("Backward: the same steps, starting at the tail with 0 as the node after it")
        return self.walk(NULL, self.tail)

    def start(self, address: int) -> None:
        """Try to walk from one address alone. Its link mixes two unknown addresses."""
        if address > self.capacity or not self.used[address]:
            self.t.note(f"Address {address} holds no node")
            return
        self.memory.mark(VALUE, address - 1, "active")
        link = self.memory.get(LINK, address - 1)
        w = self.width
        pairs = []
        for a in range(1 << w):
            b = a ^ link
            if a <= b and len(pairs) < 4:
                pairs.append(f"{binary(a, w)} xor {binary(b, w)}")
        self.t.set("link", f"{binary(link, w)} = " + " = ".join(pairs))
        self.t.note(
            f"Only address {address}: its link {link} is prev xor next, one number for two unknowns, "
            "so neither neighbour can be found"
        )
        self.memory.mark(VALUE, address - 1, "idle")
        self.t.set("link", None)

    def to_list(self) -> list[int]:
        """The values from head to tail, untraced."""
        values = []
        prev, cur = NULL, self.head
        while cur != NULL:
            values.append(self.memory.value(VALUE, cur - 1))
            prev, cur = cur, prev ^ self.memory.value(LINK, cur - 1)
        return values


def run(input: dict, t: Tracer) -> None:
    items = XorLinkedList(t, input["capacity"], input["addresses"])
    for operation in input["operations"]:
        name = operation[0]
        if name == "push_front":
            items.push_front(operation[1])
        elif name == "push_back":
            items.push_back(operation[1])
        elif name == "pop_front":
            items.pop_front()
        elif name == "pop_back":
            items.pop_back()
        elif name == "forward":
            items.forward()
        elif name == "backward":
            items.backward()
        elif name == "start":
            items.start(operation[1])
        elif name == "walk":
            items.walk(operation[1], operation[2])
