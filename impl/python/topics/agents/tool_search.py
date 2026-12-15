"""Tool search: an agent with a large catalogue of tools can put every tool definition in the
context up front, or keep only a small search tool there, search the catalogue with the words of
the task, and load the definitions of the best matches alone.

No language model runs here. The task's own wording is used as the search query, where a real
agent would write the query itself, and each task names the tool it needs so the result can be
checked. The token counts are illustrative."""

from algoviz import Tracer


def terms(text: str, ignore: list[str]) -> list[str]:
    """The distinct words of a text in order of first appearance, without the ignored ones."""
    found: list[str] = []
    for word in text.replace("_", " ").split(" "):
        if word and word not in ignore and word not in found:
            found.append(word)
    return found


def shared_terms(query: list[str], tool: list[str]) -> list[str]:
    """The query's words that also appear in the tool's name or description."""
    return [word for word in query if word in tool]


def best_matches(scores: list[int], top_k: int) -> list[int]:
    """The `top_k` tools with the highest scores above zero, earlier tool first among equals."""
    order: list[int] = []
    for tool in range(len(scores)):
        at = len(order)
        while at > 0 and scores[order[at - 1]] < scores[tool]:
            at -= 1
        order.insert(at, tool)
    return [tool for tool in order[:top_k] if scores[tool] > 0]


def compare(input: dict, t: Tracer) -> tuple[int, int, int]:
    """Serve every task both ways. Return the context tokens spent on tool definitions with every
    tool loaded up front, the tokens spent with tool search, and how many tasks got the tool they need."""
    tools = input["tools"]
    tasks = input["tasks"]
    ignore = input["ignore"]
    top_k = input["top_k"]
    search_tool = input["search_tool_tokens"]  # the definition of the search tool itself
    names = [tool["name"] for tool in tools]
    numbers = [f"task {k + 1}" for k in range(len(tasks))]
    catalogue = t.table("catalogue", names, ["tokens"] + numbers)
    spent = t.table("context tokens", ["all tools up front", "tool search"], numbers)
    chart = t.plot("tokens per task", ["all tools up front", "tool search"], "task", "context tokens")
    up_front = 0
    for k, tool in enumerate(tools):
        catalogue.set(k, 0, tool["tokens"])
        up_front += tool["tokens"]
    t.set("all definitions", up_front)

    total_up_front = 0
    total_search = 0
    served = 0
    for c, task in enumerate(tasks):
        t.set("task", task["query"])
        query = terms(task["query"], ignore)
        scores = []
        for k, tool in enumerate(tools):
            t.set("tool", tool["name"] + ": " + tool["description"])
            shared = shared_terms(query, terms(tool["name"] + " " + tool["description"], ignore))
            t.set("shared words", " ".join(shared) if shared else "none")
            scores.append(len(shared))
            catalogue.set(k, c + 1, len(shared))

        loaded = best_matches(scores, top_k)
        needed = names.index(task["needs"])
        cost = search_tool
        for k in loaded:
            cost += tools[k]["tokens"]
            catalogue.mark(k, c + 1, "target" if k == needed else "done")
        if needed in loaded:
            served += 1
        else:
            catalogue.mark(needed, c + 1, "rejected")
            if loaded:
                t.note(f'Task {c + 1} needs {task["needs"]}, but other tools share more words with the task: '
                       "the wrong definitions are loaded")
            else:
                t.note(f'Task {c + 1} needs {task["needs"]}, but its description shares no word with the task: '
                       "nothing is loaded")
        spent.set(0, c, up_front)
        spent.set(1, c, cost)
        chart.add("all tools up front", c + 1, up_front)
        chart.add("tool search", c + 1, cost)
        total_up_front += up_front
        total_search += cost
    t.set("tool", None)
    t.set("shared words", None)
    t.set("tokens up front", total_up_front)
    t.set("tokens with search", total_search)
    t.set("right tool loaded", f"{served} of {len(tasks)} tasks")
    return total_up_front, total_search, served


def run(input: dict, t: Tracer) -> None:
    t.legend("target", "Right tool, loaded")
    t.legend("done", "Loaded")
    t.legend("rejected", "Right tool, missed")
    compare(input, t)
