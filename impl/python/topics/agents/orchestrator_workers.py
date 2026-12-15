"""Orchestrator and workers: a lead agent splits a task into subtasks and hands each to a worker. A
worker reads its material in a context of its own and sends back only a short summary, so the lead's
context grows by the summaries and not by the reading. Beside them, one agent that does all the
reading itself. Nothing here calls a model: the plan and every size, in tokens, come from the input."""

from algoviz import TracedGraph, TracedGrid, Tracer

LEAD = 0  # node 0 of the graph and row 0 of the table; worker w is node w and row w
TOKENS = 0  # the only column of the table


class Contexts:
    """The context size of every agent, and whether it has outgrown the context window."""

    def __init__(self, table: TracedGrid, window: int) -> None:
        self.table = table
        self.window = window
        self.size = [0] * table.rows()

    def grow(self, row: int, tokens: int) -> None:
        """Add tokens to one agent's context."""
        self.size[row] += tokens
        self.table.set(row, TOKENS, self.size[row])
        if self.size[row] > self.window and self.size[row] - tokens <= self.window:
            self.table.mark(row, TOKENS, "rejected")  # it no longer fits in the window


def orchestrate(g: TracedGraph, table: TracedGrid, t: Tracer, task: int, window: int, overhead: int,
                subtasks: list[dict], answer: int) -> list[int]:
    """Run the lead and its workers, and the solo agent beside them. Subtask w - 1 goes to worker w; it
    has the size of the lead's brief, of each document the worker must read, and of the summary the
    worker returns. Every worker starts with `overhead` tokens of instructions. Return the final
    context sizes: the lead, each worker, then the solo agent."""
    m = len(subtasks)
    solo = m + 1  # the row of the agent that works alone
    contexts = Contexts(table, window)
    t.set("context window", window)
    g.mark_node(LEAD, "active")
    contexts.grow(LEAD, task)
    contexts.grow(solo, task)
    for w in range(1, m + 1):
        subtask = subtasks[w - 1]
        contexts.grow(LEAD, subtask["brief"])  # what the lead writes stays in its own context
        g.label_edge(LEAD, w, f"brief {subtask['brief']}")
        g.mark_node(w, "active")
        contexts.grow(w, overhead + subtask["brief"])
        for document in subtask["documents"]:
            contexts.grow(w, document)  # the reading lands in the worker's context only
            contexts.grow(solo, document)
        contexts.grow(w, subtask["summary"])
        g.label_edge(LEAD, w, f"summary {subtask['summary']}")
        contexts.grow(LEAD, subtask["summary"])  # all the lead ever sees of the reading
        if contexts.size[w] > window:
            g.mark_node(w, "rejected")
            t.note(f"{g.label(w)} needs {contexts.size[w]} tokens, more than the window of {window}: "
                   "this subtask is too big for one worker and should be split again")
        else:
            g.mark_node(w, "done")
    contexts.grow(LEAD, answer)
    contexts.grow(solo, answer)
    g.mark_node(LEAD, "rejected" if contexts.size[LEAD] > window else "done")
    return contexts.size


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "Working")
    t.legend("done", "Finished")
    t.legend("rejected", "Over the window")
    g = t.graph("team", input["graph"])
    table = t.table("context", [g.label(v) for v in range(g.size())] + ["solo agent"], ["tokens"])
    window = input["window"]
    sizes = orchestrate(g, table, t, input["task"], window, input["overhead"], input["subtasks"], input["answer"])
    lead = sizes[LEAD]
    solo = sizes[len(sizes) - 1]
    total = 0
    for size in sizes[: len(sizes) - 1]:
        total += size
    if lead > window:
        verdict = f"both are over the window of {window}"
    elif solo > window:
        verdict = f"only the lead fits the window of {window}"
    else:
        verdict = f"both fit the window of {window}"
    t.note(f"The lead ends with {lead} tokens in its context, and one agent doing all the reading itself with {solo}: {verdict}")
    t.note(f"Isolation is not free: the lead and its workers held {total} tokens between them, the solo agent {solo}")
