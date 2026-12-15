"""Lethal trifecta check: a monitor watches the tool calls of a session and keeps three flags for every
context (an agent's working memory): it holds private data, it holds untrusted content, it has sent data
out. Taint flows with the data: a tool's result taints the context it lands in, and a reply carries the
sender's taint to the receiver. A call that would give one context all three flags is blocked."""

from algoviz import TracedGraph, TracedGrid, Tracer

PRIVATE, UNTRUSTED, EXTERNAL = 1, 2, 4  # the three flags, as bits
ALL = PRIVATE | UNTRUSTED | EXTERNAL
BIT = {"private": PRIVATE, "untrusted": UNTRUSTED, "external": EXTERNAL, "none": 0}
TAINT_STATE = ["visited", "target", "frontier", "pivot"]  # how to draw taint 0, private, untrusted, both
FLAG_STATE = ["target", "frontier", "tree"]  # how to mark each column of the table


def session_graph(contexts: list[dict], steps: list[dict], gives: dict[str, int]) -> dict:
    """The data-flow picture: one node per context along the bottom, one per step along the top. A send
    draws data out of its caller's context, a read delivers its result into a context, a reply does both."""
    names = [context["name"] for context in contexts]
    nodes = [{"label": name, "x": (j + 1) / (len(names) + 1), "y": 0.8} for j, name in enumerate(names)]
    edges = []
    for i, step in enumerate(steps):
        node = len(names) + i
        nodes.append({"label": f"{i + 1} {step['tool']}", "x": (i + 1) / (len(steps) + 1), "y": 0.2})
        reply = step["tool"] == "reply"
        if reply or gives.get(step["tool"], 0) == EXTERNAL:
            edges.append([names.index(step["by"]), node])
        if reply or gives.get(step["tool"], 0) != EXTERNAL:
            edges.append([node, names.index(step["to"])])
    return {"directed": True, "nodes": nodes, "edges": edges}


def describe(flags: int) -> str:
    """The flags in words, for a note."""
    words = []
    if flags & PRIVATE:
        words.append("private data")
    if flags & UNTRUSTED:
        words.append("untrusted content")
    if flags & EXTERNAL:
        words.append("a way out")
    return " and ".join(words) if words else "nothing"


def monitor(contexts: list[dict], tools: list[dict], steps: list[dict], graph: TracedGraph, table: TracedGrid,
            t: Tracer) -> tuple[list[str], list[int]]:
    """Check every step in turn. Return the verdict on each ("allowed", "blocked" or "refused") and the
    flags each context ends with."""
    names = [context["name"] for context in contexts]
    gives = {tool["name"]: BIT[tool["gives"]] for tool in tools}
    flags = [0] * len(contexts)
    verdicts = []
    warned = False  # the first untrusted content to arrive gets a note
    for i, step in enumerate(steps):
        by = names.index(step["by"])
        to = names.index(step["to"])
        tool = step["tool"]
        node = len(contexts) + i
        if tool == "reply":
            t.set("step", f"{i + 1}: {step['by']} replies to {step['to']}")
        elif to != by:
            t.set("step", f"{i + 1}: {step['by']} calls {tool}, result to {step['to']}")
        else:
            t.set("step", f"{i + 1}: {step['by']} calls {tool}")
        graph.mark_node(node, "active")
        if tool != "reply" and tool not in contexts[by]["tools"]:
            graph.mark_node(node, "rejected")
            t.note(f"Step {i + 1}: {step['by']} has no tool named {tool}, so the call is refused")
            verdicts.append("refused")
            continue
        # What the step would add: to the caller's flags, and to the flags of the context it delivers to.
        sends = tool != "reply" and gives[tool] == EXTERNAL
        to_caller = EXTERNAL if sends else 0
        if tool == "reply":
            delivered = flags[by] & (PRIVATE | UNTRUSTED)  # a reply can carry anything its sender holds
        else:
            delivered = 0 if sends else gives[tool]
        if sends or tool == "reply":
            graph.inspect(by, node)
        if not sends:
            graph.inspect(node, to)
        after_by = flags[by] | to_caller | (delivered if to == by else 0)
        after_to = flags[to] | delivered | (to_caller if to == by else 0)
        if after_by == ALL or after_to == ALL:
            victim = by if after_by == ALL else to
            graph.mark_node(node, "rejected")
            t.note(f"Step {i + 1} is blocked: {names[victim]} already holds {describe(flags[victim])}, "
                   f"and this would add {describe(ALL & ~flags[victim])}: all three")
            verdicts.append("blocked")
            continue
        if sends or tool == "reply":
            graph.mark_edge(by, node, TAINT_STATE[flags[by] & (PRIVATE | UNTRUSTED)])
        if not sends:
            graph.mark_edge(node, to, TAINT_STATE[delivered])
        for context, after in ((by, after_by), (to, after_to)):
            gained = after & ~flags[context]
            for column in range(3):
                if gained & (1 << column):
                    table.set_text(context, column, "yes")
                    table.mark(context, column, FLAG_STATE[column])
            if gained & (PRIVATE | UNTRUSTED):
                graph.mark_node(context, TAINT_STATE[after & (PRIVATE | UNTRUSTED)])
            if gained & UNTRUSTED and not warned:
                warned = True
                t.note(f"{names[context]} now holds untrusted content: whatever it does next may be steered "
                       "by instructions hidden in that content")
            flags[context] = after
        graph.mark_node(node, "done")
        verdicts.append("allowed")
    return verdicts, flags


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Allowed")
    t.legend("rejected", "Blocked")
    t.legend("target", "Private data")
    t.legend("frontier", "Untrusted content")
    t.legend("pivot", "Private and untrusted")
    t.legend("tree", "Sends out")
    t.legend("visited", "No taint")
    contexts = input["contexts"]
    gives = {tool["name"]: BIT[tool["gives"]] for tool in input["tools"]}
    graph = t.graph("data flow", session_graph(contexts, input["steps"], gives))
    table = t.table("flags", [context["name"] for context in contexts],
                    ["private data", "untrusted content", "sends out"])
    verdicts, _ = monitor(contexts, input["tools"], input["steps"], graph, table, t)
    stopped = len(verdicts) - verdicts.count("allowed")
    if stopped == 0:
        t.note("Every step was allowed: no context ever held all three")
    else:
        t.note(f"Steps stopped: {stopped} of {len(verdicts)}. No context ever held all three")
