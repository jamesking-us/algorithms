"""Context compaction: a conversation fills a context window one turn at a time. Nothing is done
until the window overflows and the oldest turns fall out; or, past a threshold, the old turns are
replaced by a short summary; or only the stale tool results are cleared (context editing).

No language model runs here. The summary is a stand-in: `scripted_summary` keeps the turns the
script flags as decisions, one short line each, and forgets the rest."""

from algoviz import Tracer


def scripted_summary(decisions: list[int], line_tokens: int) -> int:
    """Stand-in for a model writing a summary: one line of `line_tokens` tokens per decision kept."""
    return line_tokens * len(decisions)


class Context:
    """What the model would be sent: one slot per turn, holding the tokens that turn still costs."""

    def __init__(self, input: dict, t: Tracer) -> None:
        self.t = t
        self.turns = input["turns"]
        self.window = input["window"]  # the most tokens the model can be sent
        self.threshold = input["threshold"]  # compact when the context passes this
        self.keep_recent = input["keep_recent"]  # the newest turns are never compacted
        self.line_tokens = input["summary_line_tokens"]
        self.placeholder = input["placeholder_tokens"]  # what a cleared tool result still costs
        n = len(self.turns)
        self.slots = t.array("context", [0] * n)
        self.slots.extent(0, n)
        self.held = [0] * n  # tokens each slot holds now
        self.remembers: list[list[int]] = [[] for _ in range(n)]  # the decisions each slot still carries
        self.oldest = 0  # every slot before this one is empty
        self.folded = -1  # the last slot a summary has replaced
        self.total = 0
        self.lost = 0  # decisions no longer anywhere in the context

    def add(self, i: int) -> None:
        """Turn i joins the context."""
        turn = self.turns[i]
        self.held[i] = turn["tokens"]
        self.total += turn["tokens"]
        self.slots.set(i, turn["tokens"])
        if "decision" in turn:
            self.remembers[i] = [i]
            self.slots.mark(i, "done")
        elif turn["kind"] == "tool":
            self.slots.mark(i, "visited")

    def empty(self, j: int, keep: int) -> None:
        """Cut slot j down to `keep` tokens."""
        self.total -= self.held[j] - keep
        self.held[j] = keep
        self.slots.set(j, keep)
        self.slots.mark(j, "rejected")

    def forget(self, j: int) -> None:
        """The decisions slot j carried are gone from the context."""
        for d in self.remembers[j]:
            self.lost += 1
            self.t.note(f'Lost with turn {d}: "{self.turns[d]["decision"]}"')
        self.remembers[j] = []

    def summarise(self, i: int) -> bool:
        """Replace everything older than the last `keep_recent` turns by one summary block."""
        cut = i - self.keep_recent  # the last slot to fold into the summary
        if cut <= self.folded:
            return False
        before = self.total
        decisions: list[int] = []
        for j in range(self.oldest, cut + 1):
            decisions += self.remembers[j]
            self.remembers[j] = []
            if self.held[j] > 0:
                self.empty(j, 0)
        size = scripted_summary(decisions, self.line_tokens)
        if size > 0:
            self.held[cut] = size
            self.total += size
            self.remembers[cut] = decisions
            self.slots.set(cut, size)
            self.slots.mark(cut, "target")
        self.oldest = cut
        self.folded = cut
        self.t.note(f"Over the threshold at {before} tokens: everything up to turn {cut} is replaced by a "
                    f"summary block of {size} tokens. Context is now {self.total}")
        return True

    def clear_tool_results(self, i: int) -> bool:
        """Context editing: cut every tool result older than the last `keep_recent` turns down to a placeholder."""
        before = self.total
        for j in range(self.oldest, i - self.keep_recent + 1):
            if self.turns[j]["kind"] == "tool" and self.held[j] > self.placeholder:
                self.empty(j, self.placeholder)
                self.forget(j)
        if self.total == before:
            return False
        self.t.note(f"Over the threshold at {before} tokens: old tool results are cleared, the conversation "
                    f"stays. Context is now {self.total}")
        return True

    def truncate(self, i: int) -> bool:
        """The window is full: the oldest slots fall out until the rest fits."""
        if self.total <= self.window:
            return False
        before = self.total
        while self.total > self.window and self.oldest < i:
            if self.held[self.oldest] > 0:
                self.empty(self.oldest, 0)
            self.forget(self.oldest)
            self.oldest += 1
        self.t.note(f"{before} tokens do not fit the window of {self.window}: the oldest turns are dropped. "
                    f"Context is now {self.total}")
        return True


def converse(input: dict, t: Tracer) -> Context:
    """Play the scripted conversation through the context window with the input's strategy."""
    strategy = input["strategy"]
    context = Context(input, t)
    series = ["context", "window"] if strategy == "none" else ["context", "threshold", "window"]
    chart = t.plot("context size", series, "turn", "tokens")
    decisions = 0
    for i in range(len(context.turns)):
        context.add(i)
        if "decision" in context.turns[i]:
            decisions += 1
        chart.add("context", i, context.total)
        if strategy != "none":
            chart.add("threshold", i, context.threshold)
        chart.add("window", i, context.window)
        changed = False
        if strategy == "summarise" and context.total > context.threshold:
            changed = context.summarise(i)
        elif strategy == "clear-tool-results" and context.total > context.threshold:
            changed = context.clear_tool_results(i)
        if context.truncate(i):
            changed = True
        if changed:
            chart.add("context", i + 0.5, context.total)
        t.set("context tokens", context.total)
        if "decision" in context.turns[i] or changed:
            t.set("decisions kept", f"{decisions - context.lost} of {decisions}")
    return context


def run(input: dict, t: Tracer) -> None:
    t.legend("visited", "Tool result")
    t.legend("done", "Decision")
    t.legend("target", "Summary")
    t.legend("rejected", "Cleared or dropped")
    converse(input, t)
