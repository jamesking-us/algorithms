"""Prompt chaining: a fixed sequence of model calls, each working on the output of the one before, with a
check written in ordinary code (a gate) after every step. A failed gate stops the chain, so the later
steps are never paid for. The model calls here are stand-ins: simple rules on the words of the text."""

from algoviz import TracedGraph, TracedGrid, TracedText, Tracer

IN, OUT, GATE = 0, 1, 2  # the columns of the calls table


def scripted_step(step: dict, text: str) -> str:
    """The stand-in for one model call: apply the step's rule to the words of the text."""
    words = text.split()
    op = step["op"]
    if op == "first":  # keep the first n words, as a crude summary
        words = words[: step["n"]]
    elif op == "upper":  # capitals, as a headline
        words = [word.upper() for word in words]
    elif op == "append":  # add fixed words at the end
        words = words + step["text"].split()
    elif op == "drop":  # remove every copy of a word
        words = [word for word in words if word != step["text"]]
    elif op == "swap":  # replace a word by another
        words = [step["to"] if word == step["text"] else word for word in words]
    return " ".join(words)


def gate_passes(step: dict, text: str) -> bool:
    """The check after a step: plain code, not a model."""
    words = text.split()
    gate = step["gate"]
    if gate == "max":
        return len(words) <= step["gate_n"]
    if gate == "min":
        return len(words) >= step["gate_n"]
    if gate == "has":
        return step["gate_word"] in words
    if gate == "lacks":
        return step["gate_word"] not in words
    return True  # "none": no check


def gate_text(step: dict) -> str:
    """A gate as a few words, to label the edge it guards."""
    gate = step["gate"]
    if gate == "max":
        return f"at most {step['gate_n']} words"
    if gate == "min":
        return f"at least {step['gate_n']} words"
    if gate == "has":
        return f"has {step['gate_word']}"
    if gate == "lacks":
        return f"no {step['gate_word']}"
    return "no check"


def prompt_chain(g: TracedGraph, data: TracedText, calls: TracedGrid, t: Tracer, steps: list[dict]) -> tuple[int, str, int]:
    """Run the chain on the text in `data`. Node 0 of the graph is the input, node k the k-th step and
    the last node the output. Return the number of the step whose gate failed (0 if none did), the
    text at the end, and the tokens used (words read plus words written, over the calls made)."""
    n = len(steps)
    for k in range(n):
        g.label_edge(k + 1, k + 2, gate_text(steps[k]))
    g.mark_node(0, "done")
    tokens = 0
    for k in range(n):
        node = k + 1
        g.mark_edge(node - 1, node, "path")
        g.mark_node(node, "active")
        before = data.to_string()
        after = scripted_step(steps[k], before)
        data.splice(0, len(before), after)
        row = calls.add_row(g.label(node))
        calls.set(row, IN, len(before.split()))
        calls.set(row, OUT, len(after.split()))
        tokens += len(before.split()) + len(after.split())
        t.set("tokens used", tokens)
        if not gate_passes(steps[k], after):
            calls.set_text(row, GATE, "fail")
            calls.mark(row, GATE, "rejected")
            g.mark_node(node, "rejected")
            g.mark_edge(node, node + 1, "rejected")
            skipped = n - node
            if skipped == 0:
                t.note(f"The gate after {g.label(node)} fails ({gate_text(steps[k])}): nothing is delivered")
            else:
                t.note(f"The gate after {g.label(node)} fails ({gate_text(steps[k])}): the chain stops, "
                       f"and the {skipped} later {'step is' if skipped == 1 else 'steps are'} never called")
            return node, after, tokens
        calls.set_text(row, GATE, "ok")
        calls.mark(row, GATE, "done")
        g.mark_node(node, "done")
    g.mark_edge(n, n + 1, "path")
    g.mark_node(n + 1, "done")
    return 0, data.to_string(), tokens


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "Running")
    t.legend("done", "Passed")
    t.legend("rejected", "Stopped at the gate")
    t.legend("path", "Handed on")
    g = t.graph("chain", input["graph"])
    data = t.text("data", input["text"])
    calls = t.table("calls", [], ["in", "out", "gate"])
    prompt_chain(g, data, calls, t, input["steps"])
