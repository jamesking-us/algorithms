"""Traces and spans: a trace arrives as a flat list of span records, each naming its parent. Link the
records into a tree, then walk it bottom-up: a span's time is its end minus its start, its self time is
what is left once the stretches covered by its children are taken out, and its tokens add up over its
subtree. The slowest path follows the longest child down from the root."""

from algoviz import TracedGrid, TracedNode, TracedNodes, Tracer

START, END, TIME, SELF, TOKENS, ALL_TOKENS = 0, 1, 2, 3, 4, 5  # the columns of the table


class Span:
    def __init__(self, record: dict, row: int, view: TracedNode) -> None:
        self.id: int = record["id"]
        self.parent_id: int = record["parent"]  # 0 for a root
        self.name: str = record["name"]
        self.start: int = record["start"]
        self.end: int = record["end"]
        self.tokens: int = record["tokens"]
        self.row = row  # its row of the table
        self.view = view  # its node on screen
        self.children: list[Span] = []
        self.orphan = False  # True if its parent is not in the trace
        self.time = 0
        self.self_time = 0
        self.all_tokens = 0


def assemble(records: list[dict], nodes: TracedNodes, table: TracedGrid, t: Tracer) -> list["Span"]:
    """Make a span of each record and hang it under its parent. Return the roots, in input order: the
    spans with no parent, and the orphans whose parent is not in the trace."""
    spans = []
    by_id: dict[int, Span] = {}
    for row, record in enumerate(records):
        span = Span(record, row, nodes.create(record["id"], record["name"]))
        table.set(row, START, span.start)
        table.set(row, END, span.end)
        table.set(row, TOKENS, span.tokens)
        spans.append(span)
        by_id[span.id] = span
    roots = []
    for span in spans:
        if span.parent_id == 0:
            roots.append(span)
        elif span.parent_id in by_id:
            by_id[span.parent_id].children.append(span)
        else:
            span.orphan = True
            span.view.mark("rejected")
            t.note(f"Span {span.id} ({span.name}) names parent {span.parent_id}, which is not in the trace: "
                   "it is an orphan, kept as a root of its own")
            roots.append(span)
    for span in spans:
        if span.children:
            by_start(span.children)
            span.view.set_children([child.view for child in span.children])
    return roots


def by_start(children: list["Span"]) -> None:
    """Insertion sort by start time; spans that start together stay in input order."""
    for i in range(1, len(children)):
        span = children[i]
        j = i
        while j > 0 and children[j - 1].start > span.start:
            children[j] = children[j - 1]
            j -= 1
        children[j] = span


def measure(span: "Span", table: TracedGrid) -> None:
    """Post-order: finish the children, then fill in this span's time, self time and subtree tokens."""
    span.view.mark("active")
    span.all_tokens = span.tokens
    covered = 0  # how much of this span its children cover; they may overlap each other
    reached = span.start  # the children cover everything up to here, as far as they have been counted
    for child in span.children:
        measure(child, table)
        span.all_tokens += child.all_tokens
        begin = max(child.start, reached)
        finish = min(child.end, span.end)
        if finish > begin:
            covered += finish - begin
            reached = finish
    span.time = span.end - span.start
    span.self_time = span.time - covered
    table.set(span.row, TIME, span.time)
    table.set(span.row, SELF, span.self_time)
    table.set(span.row, ALL_TOKENS, span.all_tokens)
    span.view.note(f"{span.time} ms")
    span.view.mark("rejected" if span.orphan else "visited")


def slowest_path(root: "Span", table: TracedGrid) -> list["Span"]:
    """From the root, step into the longest child, until a span spends more time in itself than in any
    one child. Return the spans on the path."""
    path = []
    span = root
    while True:
        path.append(span)
        span.view.mark("path")
        longest = None
        for child in span.children:
            if longest is None or child.time > longest.time:
                longest = child
        if longest is None or longest.time < span.self_time:
            table.mark(span.row, SELF, "path")
            return path
        span = longest


def run(input: dict, t: Tracer) -> None:
    t.legend("rejected", "Orphan")
    t.legend("path", "Slowest path")
    records = input["spans"]
    nodes = t.nodes("trace", "tree")
    table = t.table("spans", [f"{r['id']} {r['name']}" for r in records],
                    ["start", "end", "time", "self time", "tokens", "all tokens"])
    roots = assemble(records, nodes, table, t)
    if not roots:
        t.note("No span is a root: the parent links run in a circle")
        return
    for root in roots:
        measure(root, table)
    main = roots[0]
    last = slowest_path(main, table)[-1]
    t.note(f"The run took {main.time} ms and {main.all_tokens} tokens. The slowest path ends at span {last.id} "
           f"({last.name}), with {last.self_time} ms of its own")
