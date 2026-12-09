"""Floyd's cycle finding: a tortoise and a hare on a linked list that may loop back on itself."""

from algoviz import TracedNode, TracedNodes, Tracer


def find_cycle(nodes: TracedNodes, t: Tracer, head: TracedNode | None) -> tuple[TracedNode | None, int]:
    """Return the first node of the cycle and the cycle's length, or (None, 0) if the list ends."""
    # Phase 1: the hare takes two steps for every one the tortoise takes.
    tortoise = hare = head
    nodes.pointer("tortoise", tortoise)
    nodes.pointer("hare", hare)
    steps = 0
    met = False
    while hare is not None and hare.next is not None:
        tortoise = tortoise.next
        hare = hare.next.next
        steps += 1
        t.set("steps", steps)
        nodes.pointer("tortoise", tortoise)
        nodes.pointer("hare", hare)
        if tortoise is hare:
            met = True
            break
    if not met:
        t.note("The hare reached the end of the list: there is no cycle")
        return None, 0
    hare.mark("pivot")
    t.note("They meet inside the cycle")

    # Phase 2: from the head and from the meeting point, at the same speed, they meet at the start.
    tortoise = head
    nodes.pointer("tortoise", tortoise)
    while tortoise is not hare:
        tortoise = tortoise.next
        hare = hare.next
        nodes.pointer("tortoise", tortoise)
        nodes.pointer("hare", hare)
    start = tortoise
    start.mark("target")
    nodes.drop("tortoise")

    # Phase 3: walk once round the cycle to measure it.
    length = 1
    t.set("length", length)
    hare = start.next
    nodes.pointer("hare", hare)
    while hare is not start:
        hare.mark("path")
        length += 1
        t.set("length", length)
        hare = hare.next
        nodes.pointer("hare", hare)
    nodes.drop("hare")
    return start, length


def build(nodes: TracedNodes, values: list[int], cycle_start: int) -> TracedNode | None:
    """Link the values into a list; the last node links back to node cycle_start, if it is not -1."""
    created = [nodes.create(value) for value in values]
    for i in range(len(created) - 1):
        created[i].next = created[i + 1]
    if created:
        nodes.pointer("head", created[0])
        if cycle_start >= 0:
            created[-1].next = created[cycle_start]
    return created[0] if created else None


def run(input: dict, t: Tracer) -> None:
    nodes = t.nodes("list", layout="list")
    head = build(nodes, input["values"], input["cycle_start"])
    find_cycle(nodes, t, head)
