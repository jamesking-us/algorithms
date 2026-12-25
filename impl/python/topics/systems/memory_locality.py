"""The same values added up twice: once from an array, once from a linked list. Both walks visit every value
once, so both are O(n). Memory is read through a small cache that fetches a whole line of neighbouring words at
a time and gives up the line least recently used. The array's values are neighbours, so one fetch serves
several of them. A list node can be anywhere, and it also holds the address of the next node, so the list may
need a fetch for every node. How many depends on where the nodes are, which the input decides."""

from algoviz import Tracer

VALUE, NEXT = range(2)  # the first two words of a node; any others are never read here
END = -1  # the next address of the last node
WORDS, USED = range(2)  # columns of the cache table


class Memory:
    """The words the walks can read, and a fully associative cache of `capacity` lines of `line` words in front."""

    def __init__(self, contents: dict[int, tuple[int, str]], line: int, capacity: int, t: Tracer) -> None:
        self.t = t
        self.contents = contents  # address -> the word as a number, and how to show it
        self.line = line
        self.capacity = capacity
        self.numbers = sorted({address // line for address in contents})  # the lines that hold anything
        self.grid = t.table("memory", [self.span(n) for n in self.numbers], [f"+{k}" for k in range(line)])
        for address in sorted(contents):
            self.grid.set_text(self.numbers.index(address // line), address % line, contents[address][1])
        self.table = t.table("cache", [f"slot {s}" for s in range(capacity)], ["words", "last use"])
        self.touched: set[int] = set()  # addresses that already have a mark
        self.explained: set[str] = set()
        self.held = [-1] * capacity  # the line in each slot, -1 while it is empty
        self.used = [-1] * capacity  # the read that last used each slot
        self.reads = self.hits = self.misses = 0

    def span(self, number: int) -> str:
        return f"{number * self.line}-{number * self.line + self.line - 1}"

    def start(self) -> None:
        """Begin a walk with an empty cache and the counters at zero."""
        for slot in range(self.capacity):
            if self.held[slot] != -1:
                self.held[slot] = -1
                self.used[slot] = -1
                self.table.clear(slot, WORDS)
                self.table.clear(slot, USED)
                self.table.mark(slot, WORDS, "idle")
        self.reads = self.hits = self.misses = 0
        self.t.set("reads", 0)
        self.t.set("hits", 0)
        self.t.set("misses", 0)

    def explain(self, topic: str, text: str) -> None:
        """Say something the first time it happens."""
        if topic not in self.explained:
            self.explained.add(topic)
            self.t.note(text)

    def read(self, address: int) -> int:
        """Read one word, through the cache."""
        number = address // self.line
        row = self.numbers.index(number)
        self.grid.get(row, address % self.line)
        self.reads += 1
        self.t.set("reads", self.reads)
        self.touched.add(address)
        if number in self.held:
            slot = self.held.index(number)
            state = "done"
            self.hits += 1
            self.t.set("hits", self.hits)
            self.grid.mark(row, address % self.line, state)
            self.explain("hit", f"Word {address} is already in the cache: a hit, with no trip to memory")
        else:
            state = "frontier"
            self.misses += 1
            self.t.set("misses", self.misses)
            self.grid.mark(row, address % self.line, state)
            self.explain("miss", f"Word {address} is not in the cache: a miss. Memory answers with the whole line, "
                                 f"words {self.span(number)}")
            slot = self.fetch(number, row)
        self.used[slot] = self.reads
        self.table.set(slot, USED, self.reads)
        self.table.mark(slot, WORDS, state)
        return self.contents[address][0]

    def fetch(self, number: int, row: int) -> int:
        """Bring a line into the slot least recently used. Returns the slot."""
        slot = self.used.index(min(self.used))  # an empty slot has never been used, so it goes first
        if self.held[slot] != -1:
            self.explain("full", f"The cache is full: words {self.span(self.held[slot])}, the least recently used, "
                                 f"make room for {self.span(number)}")
        self.held[slot] = number
        self.table.set_text(slot, WORDS, self.span(number))
        for k in range(self.line):
            neighbour = number * self.line + k
            if neighbour not in self.touched:
                self.touched.add(neighbour)
                self.grid.mark(row, k, "visited")
        return slot


def sum_array(memory: Memory, start: int, size: int, chart, t: Tracer) -> int:
    """Element i is at start + i, so the address needs no reading."""
    total = 0
    t.set("sum", total)
    for i in range(size):
        t.set("address", start + i)
        total += memory.read(start + i)
        t.set("sum", total)
        chart.add("array", i + 1, memory.misses)
    return total


def sum_list(memory: Memory, head: int, chart, t: Tracer) -> int:
    """Each node must be read to learn where the next one is."""
    total = 0
    t.set("sum", total)
    visited = 0
    node = head
    while node != END:
        t.set("address", node)
        total += memory.read(node + VALUE)
        t.set("sum", total)
        node = memory.read(node + NEXT)
        visited += 1
        chart.add("linked list", visited, memory.misses)
    return total


def lay_out(values: list[int], nodes: list[int], node_words: int) -> dict[int, tuple[int, str]]:
    """The array from address 0, and node k of the list at address nodes[k]."""
    contents = {i: (value, str(value)) for i, value in enumerate(values)}
    for k, (value, node) in enumerate(zip(values, nodes)):
        after = nodes[k + 1] if k + 1 < len(nodes) else END
        contents[node + VALUE] = (value, str(value))
        contents[node + NEXT] = (after, "end" if after == END else f"→{after}")
        for extra in range(2, node_words):
            contents[node + extra] = (0, "other")
    return contents


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Hit")
    t.legend("frontier", "Miss")
    t.legend("visited", "Came with the line")
    values = input["values"]
    nodes = input["nodes"]
    node_words = input["node_words"]
    line = input["line"]
    size = len(values)
    memory = Memory(lay_out(values, nodes, node_words), line, input["lines"], t)
    chart = t.plot("misses so far", ["array", "linked list"], "elements visited", "misses")
    chart.add("array", 0, 0)
    chart.add("linked list", 0, 0)
    memory.start()
    t.note(f"Each row of memory is one line: {line} words that are fetched together, named by their addresses. "
           f"First the array: {size} values side by side from address 0")
    array_sum = sum_array(memory, 0, size, chart, t)
    array_reads, array_misses = memory.reads, memory.misses
    memory.start()
    unread = ", and the walk does not need the rest" if node_words > 2 else ""
    t.note(f"Now the linked list, with the cache empty again: the same {size} values in nodes of {node_words} words. "
           f"The first word is the value, the second is the address of the next node{unread}. "
           f"The first node is at {nodes[0]}")
    list_sum = sum_list(memory, nodes[0], chart, t)
    t.note(f"Array: sum {array_sum}, reads {array_reads}, misses {array_misses}. "
           f"Linked list: sum {list_sum}, reads {memory.reads}, misses {memory.misses}")
