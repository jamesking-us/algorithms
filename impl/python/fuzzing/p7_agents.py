from algoviz import Prng

from . import generator

WORDS = ["stock", "order", "late", "paid", "open", "north", "south", "total", "error", "ship"]
NUMBERS = ["0", "7", "12", "30", "250", "4096", "999999", "1234567"]


def pick(prng: Prng, items: list):
    return items[prng.next_int(len(items))]


def sentence(prng: Prng, low: int, high: int, vocabulary: list[str]) -> str:
    """Between low and high words of the vocabulary, single spaces between them."""
    return " ".join(pick(prng, vocabulary) for _ in range(low + prng.next_int(high - low + 1)))


@generator("agents/agent-loop")
def scripted_agent(prng: Prng) -> dict:
    """One to three files of words and numbers, and up to six rules for the scripted model. A rule's
    calls are well formed most of the time; now and then one names a tool that does not exist, a file
    that is not there, or a placeholder past the end of the last results."""
    names = [f"f{k}.txt" for k in range(1 + prng.next_int(3))]
    files = [[name, sentence(prng, 1, 4, WORDS + NUMBERS)] for name in names]
    places = ["$1", "$2", "$3", "$5", "$9"]

    def call() -> list[str]:
        kind = prng.next_int(8)
        if kind <= 2:
            return ["search", pick(prng, WORDS + NUMBERS + places)]
        if kind <= 4:
            return ["read", pick(prng, names + names + places + ["gone.txt"])]
        if kind <= 6:
            first = pick(prng, NUMBERS + places)
            return ["add", first, pick(prng, NUMBERS + places)]
        return [pick(prng, ["delete", "read", "add"]), pick(prng, WORDS)] + (["now"] if prng.next_int(2) == 0 else [])

    rules = []
    for k in range(1 + prng.next_int(6)):
        after = pick(prng, ["user", "search", "search", "read", "read", "add", "delete"])
        has = pick(prng, WORDS + NUMBERS + names) if prng.next_int(3) == 0 else ""
        if k == 0 and prng.next_int(8) != 0:  # nearly always a rule that answers the user with a tool call
            after, has = "user", ""
        if prng.next_int(5) == 0:
            rules.append({"after": after, "has": has, "calls": [], "answer": sentence(prng, 1, 4, WORDS + places)})
        else:
            rules.append({"after": after, "has": has, "calls": [call() for _ in range(1 + prng.next_int(3))], "answer": ""})
    return {"task": sentence(prng, 1, 5, WORDS + NUMBERS), "files": files, "rules": rules,
            "max_turns": 1 + prng.next_int(8), "repeat_limit": 2 + prng.next_int(2)}


@generator("agents/prompt-chaining")
def chain_of_steps(prng: Prng) -> dict:
    """One to five steps over a text of up to eight words, each with a random rule and a random gate.
    A step may leave no words at all."""
    count = 1 + prng.next_int(5)
    steps = []
    for _ in range(count):
        op = pick(prng, ["first", "upper", "append", "drop", "swap"])
        gate = pick(prng, ["max", "min", "has", "lacks", "none"])
        steps.append({"op": op, "n": prng.next_int(7), "text": sentence(prng, 1, 2, WORDS[:5]) if op == "append" else pick(prng, WORDS[:5]),
                      "to": pick(prng, WORDS), "gate": gate, "gate_n": prng.next_int(9),
                      "gate_word": pick(prng, WORDS[:5] + [word.upper() for word in WORDS[:3]])})
    labels = ["input"] + [f"step {k}" for k in range(1, count + 1)] + ["output"]
    return {"text": sentence(prng, 0, 8, WORDS[:5]),
            "graph": {"directed": True, "nodes": [{"label": label} for label in labels],
                      "edges": [[k, k + 1] for k in range(count + 1)]},
            "steps": steps}


@generator("agents/routing")
def requests_to_route(prng: Prng) -> dict:
    """One to four routes with up to four keywords each (lists may overlap or be empty), a default
    route, and up to six requests, each meant for a random handler."""
    routes = 1 + prng.next_int(4)
    labels = ["router"] + [f"route {r}" for r in range(1, routes + 1)] + ["default"]
    keywords = [[pick(prng, WORDS) for _ in range(prng.next_int(5))] for _ in range(routes)]
    requests = [{"text": sentence(prng, 1, 7, WORDS + ["the", "is", "my"]), "expected": 1 + prng.next_int(routes + 1)}
                for _ in range(1 + prng.next_int(6))]
    return {"graph": {"directed": True, "nodes": [{"label": label} for label in labels],
                      "edges": [[0, v] for v in range(1, routes + 2)]},
            "keywords": keywords, "costs": [0] + [1 + prng.next_int(9) for _ in range(routes + 1)],
            "min_score": prng.next_int(4), "requests": requests}


@generator("agents/self-consistency-voting")
def votes_or_sections(prng: Prng) -> dict:
    """One time in four a job of up to 12 items cut into sections; otherwise a vote of up to 15 answers
    among two to five options, measured over a few sizes of vote."""
    if prng.next_int(4) == 0:
        items = [1 + prng.next_int(60) for _ in range(1 + prng.next_int(12))]
        return {"items": items, "workers": 1 + prng.next_int(min(len(items), 4))}
    options = 2 + prng.next_int(4)
    first = prng.next_int(101)
    second = (first + 1 + prng.next_int(100)) % 101  # a different chance, so the two series have different names
    sizes = [1 + prng.next_int(3)]
    for _ in range(1 + prng.next_int(3)):
        sizes.append(sizes[-1] + 1 + prng.next_int(3))
    return {"seed": prng.next_int(1_000_000), "options": options, "truth": prng.next_int(options),
            "weights": [1 + prng.next_int(9) for _ in range(options - 1)], "p": [first, second],
            "samples": 1 + prng.next_int(15), "sizes": sizes, "trials": 20 + prng.next_int(41)}


@generator("agents/orchestrator-workers")
def lead_and_workers(prng: Prng) -> dict:
    """One to four workers, each with a brief, up to four documents and a summary, and a context window
    that some of the agents may outgrow."""
    workers = 1 + prng.next_int(4)
    subtasks = [{"brief": 2 + prng.next_int(14), "documents": [10 + prng.next_int(81) for _ in range(prng.next_int(5))],
                 "summary": 3 + prng.next_int(38)} for _ in range(workers)]
    labels = ["lead"] + [f"worker {w}" for w in range(1, workers + 1)]
    return {"graph": {"directed": True, "nodes": [{"label": label} for label in labels],
                      "edges": [[0, w] for w in range(1, workers + 1)]},
            "task": 5 + prng.next_int(36), "window": 50 + prng.next_int(251), "overhead": prng.next_int(21),
            "answer": 5 + prng.next_int(36), "subtasks": subtasks}


@generator("agents/evaluator-optimizer")
def draft_and_rules(prng: Prng) -> dict:
    """A draft of up to ten characters and one to five rules, which may contradict each other; the
    evaluator checks some or all of them and reports up to three failures a round."""
    alphabet = "abcxyXY z19.!-"
    rules = []
    for _ in range(1 + prng.next_int(5)):
        kind = pick(prng, ["min", "max", "digit", "upper", "nospace", "ends", "without"])
        ch = alphabet[prng.next_int(len(alphabet))] if kind in ("ends", "without") else ""
        rules.append({"kind": kind, "n": prng.next_int(13), "ch": ch})
    return {"draft": "".join(alphabet[prng.next_int(len(alphabet))] for _ in range(prng.next_int(11))), "rules": rules,
            "checked": 1 + prng.next_int(len(rules)), "feedback_limit": 1 + prng.next_int(3), "max_rounds": 1 + prng.next_int(6)}


@generator("agents/task-graph-scheduling")
def tasks_and_agents(prng: Prng) -> dict:
    """Up to eight tasks of 1 to 6 units with dependencies that point from a lower-numbered task to a
    higher one, one to four agents, and an attempt that fails now and then."""
    n = 1 + prng.next_int(8)
    edges = []
    for v in range(1, n):
        for u in range(v):
            if prng.next_int(4) == 0:
                edges.append([u, v])
    prng.shuffle(edges)
    return {"agents": 1 + prng.next_int(4), "durations": [1 + prng.next_int(6) for _ in range(n)],
            "failures": [prng.next_int(3) if prng.next_int(5) == 0 else 0 for _ in range(n)],
            "graph": {"directed": True, "nodes": [{"label": f"T{u + 1}"} for u in range(n)], "edges": edges}}


@generator("agents/durable-execution")
def workflow_with_crashes(prng: Prng) -> dict:
    """One to six steps, up to three crash points in any order (some can never strike), and a rewind
    one time in three."""
    n = 1 + prng.next_int(6)
    crashes = [[prng.next_int(n), pick(prng, ["before", "after"])] for _ in range(prng.next_int(4))]
    rewind_after = prng.next_int(n) if prng.next_int(3) == 0 else -1
    rewind_to = prng.next_int(rewind_after + 1) if rewind_after >= 0 else 0
    return {"steps": [f"step {s + 1}" for s in range(n)], "crashes": crashes, "rewind_after": rewind_after, "rewind_to": rewind_to}


@generator("agents/merge-queue")
def branches_to_merge(prng: Prng) -> dict:
    """One to three files of 4 to 10 lines and up to six branches, each changing one or two ranges of
    lines. Most branches pass their tests; some fail, and some break on top of another branch."""
    files = [f"{name}.py" for name in ["api", "db", "ui"][: 1 + prng.next_int(3)]]
    lines = 4 + prng.next_int(7)
    count = 1 + prng.next_int(6)
    branches = []
    for _ in range(count):
        changes = []
        for _ in range(1 + prng.next_int(2)):
            lo = 1 + prng.next_int(lines)
            changes.append([prng.next_int(len(files)), lo, min(lines, lo + prng.next_int(4))])
        branches.append({"changes": changes, "tests": "fail" if prng.next_int(6) == 0 else "pass",
                         "breaks_with": 1 + prng.next_int(count) if prng.next_int(4) == 0 else 0})
    return {"files": files, "lines": lines, "resubmit": prng.next_int(3) != 0, "branches": branches}
