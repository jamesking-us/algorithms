from algoviz import Prng

from . import generator


@generator("agents/pass-at-k")
def eval_grid(prng: Prng) -> dict:
    """One to 12 tasks with success rates from 0 to 100 percent, each tried 1 to 8 times."""
    tasks = 1 + prng.next_int(12)
    rates = []
    for _ in range(tasks):
        kind = prng.next_int(4)
        rates.append(0 if kind == 0 else 100 if kind == 1 else prng.next_int(101))
    return {"rates": rates, "attempts": 1 + prng.next_int(8), "seed": prng.next_int(1_000_000)}


@generator("agents/elo-rating")
def comparisons(prng: Prng) -> dict:
    """Two to six models, and either a list of given games or hidden strengths to draw games from."""
    count = 2 + prng.next_int(5)
    names = [chr(ord("A") + i) for i in range(count)]
    k = [8, 16, 24, 32, 64][prng.next_int(5)]
    if prng.next_int(2) == 0:
        games = []
        for _ in range(prng.next_int(30)):
            winner = prng.next_int(count)
            loser = prng.next_int(count - 1)
            if loser >= winner:
                loser += 1
            games.append([winner, loser])
        return {"models": names, "k": k, "games": games}
    strengths = [1000 + prng.next_int(1000) for _ in range(count)]
    return {"models": names, "strengths": strengths, "rounds": prng.next_int(40), "seed": prng.next_int(1_000_000),
            "k": k}


@generator("agents/trace-tree")
def span_records(prng: Prng) -> dict:
    """A random tree of 1 to 14 spans, children inside their parent's time and sometimes overlapping
    each other, listed in shuffled order, and sometimes with one record dropped to leave orphans."""
    count = 1 + prng.next_int(14)
    spans = [{"id": 1, "parent": 0, "name": "run", "start": 0, "end": 200 + prng.next_int(4000), "tokens": 0}]
    names = ["model", "search", "read", "tests", "turn", "edit"]
    for number in range(2, count + 1):
        parent = spans[prng.next_int(len(spans))]
        length = parent["end"] - parent["start"]
        start = parent["start"] + prng.next_int(length + 1)
        end = start + prng.next_int(parent["end"] - start + 1)
        spans.append({"id": number, "parent": parent["id"], "name": names[prng.next_int(len(names))],
                      "start": start, "end": end, "tokens": prng.next_int(3) * prng.next_int(2000)})
    if count > 2 and prng.next_int(3) == 0:
        del spans[1 + prng.next_int(count - 1)]
    if prng.next_int(2) == 0:
        root = spans[0]
        rest = spans[1:]
        prng.shuffle(rest)
        spans = [root] + rest
    return {"spans": spans}


@generator("agents/retry-with-backoff")
def herd(prng: Prng) -> dict:
    """One to 14 clients, many arriving together, a capacity of 1 to 4 and any of the four strategies."""
    clients = 1 + prng.next_int(14)
    arrivals = [0 if prng.next_int(2) == 0 else prng.next_int(8) for _ in range(clients)]
    strategy = ["immediate", "fixed", "exponential", "jitter"][prng.next_int(4)]
    base = 1 + prng.next_int(3)
    return {"arrivals": arrivals, "capacity": 1 + prng.next_int(4), "steps": 1 + prng.next_int(30),
            "strategy": strategy, "base": base, "limit": base + prng.next_int(12), "seed": prng.next_int(1_000_000)}


@generator("agents/lethal-trifecta")
def session(prng: Prng) -> dict:
    """One to three contexts with random tool sets, and 1 to 10 steps: tool calls (some for tools the
    caller lacks, some delivering their result to another context) and replies between contexts."""
    tools = [{"name": "inbox", "gives": "private"}, {"name": "files", "gives": "private"},
             {"name": "web", "gives": "untrusted"}, {"name": "send", "gives": "external"},
             {"name": "clock", "gives": "none"}]
    names = ["lead", "worker", "held"][: 1 + prng.next_int(3)]
    contexts = []
    for name in names:
        contexts.append({"name": name, "tools": [tool["name"] for tool in tools if prng.next_int(3) > 0]})
    steps = []
    for _ in range(1 + prng.next_int(10)):
        by = names[prng.next_int(len(names))]
        to = names[prng.next_int(len(names))] if prng.next_int(3) == 0 else by
        if to != by and prng.next_int(2) == 0:
            steps.append({"by": by, "tool": "reply", "to": to})
        else:
            steps.append({"by": by, "tool": tools[prng.next_int(len(tools))]["name"], "to": to})
    return {"contexts": contexts, "tools": tools, "steps": steps}


@generator("agents/property-based-shrinking")
def buggy_function(prng: Prng) -> dict:
    """One of the three buggy functions, lists of up to 1 to 7 numbers below 1 to 40, and 1 to 12 tests."""
    return {"function": ["largest", "sum", "sort"][prng.next_int(3)], "max_length": 1 + prng.next_int(7),
            "max_value": prng.next_int(40), "tests": 1 + prng.next_int(12), "seed": prng.next_int(1_000_000)}


@generator("agents/judge-agreement")
def judged_items(prng: Prng) -> dict:
    """One to 24 items with human labels, and a judge's labels either given or drawn with flip rates.
    Sometimes every label is the same, where kappa has no value of its own."""
    count = 1 + prng.next_int(24)
    lean = [0, 50, 90, 100][prng.next_int(4)]
    human = [1 if prng.next_int(100) < lean else 0 for _ in range(count)]
    if prng.next_int(2) == 0:
        return {"human": human, "judge": [1 if prng.next_int(100) < lean else 0 for _ in range(count)]}
    return {"human": human, "pass_to_fail": prng.next_int(101), "fail_to_pass": prng.next_int(101),
            "seed": prng.next_int(1_000_000)}


@generator("agents/time-horizon")
def task_outcomes(prng: Prng) -> dict:
    """One or two systems, each with 2 to 20 tasks of 1 to 480 minutes that pass less often the longer
    they are, with noise; sometimes everything passes or everything fails."""
    plane = {"x_min": 0, "x_max": 9, "y_min": 0, "y_max": 1, "x_label": "task length (log2 of minutes)",
             "y_label": "chance of success"}
    systems = []
    for s in range(1 + prng.next_int(2)):
        limit = 1 + prng.next_int(480)
        kind = prng.next_int(6)
        tasks = []
        for _ in range(2 + prng.next_int(19)):
            minutes = 1 + prng.next_int(480)
            passed = minutes <= limit
            if prng.next_int(5) == 0:
                passed = not passed
            if kind == 0:
                passed = True
            elif kind == 1:
                passed = False
            tasks.append([minutes, 1 if passed else 0])
        systems.append({"name": f"system {'AB'[s]}", "tasks": tasks})
    return {"plane": plane, "systems": systems}


@generator("agents/model-cascade")
def requests(prng: Prng) -> dict:
    """One to 20 requests of any difficulty, a trustworthy or an overconfident cheap model, and up to 10
    thresholds in increasing order, ending with 100, which escalates everything."""
    thresholds = sorted({prng.next_int(100) for _ in range(prng.next_int(10))}) + [100]
    return {"difficulties": [prng.next_int(101) for _ in range(1 + prng.next_int(20))],
            "overconfident": prng.next_int(2) == 0, "seed": prng.next_int(1_000_000), "thresholds": thresholds,
            "cheap_cost": 1 + prng.next_int(3), "costly_cost": 1 + prng.next_int(40),
            "costly_accuracy": 50 + prng.next_int(51)}


@generator("agents/hash-chain-audit-log")
def audit_records(prng: Prng) -> dict:
    """One to 10 short records, and usually an edit to one of them with some number of later hashes
    recomputed (none, a few, or all of them)."""
    words = ["read", "edit", "run", "push", "deploy", "plan", "tests", "main", "key", "logs", "a1", "a2", "a3"]
    records = []
    for _ in range(1 + prng.next_int(10)):
        records.append(" ".join(words[prng.next_int(len(words))] for _ in range(1 + prng.next_int(3))))
    data = {"records": records}
    if prng.next_int(4) > 0:
        row = prng.next_int(len(records))
        content = records[row] if prng.next_int(5) == 0 else words[prng.next_int(len(words))] + " x"
        data["tamper"] = {"row": row, "content": content, "rehash": [0, 1, 2, len(records)][prng.next_int(4)]}
    return data


@generator("agents/secret-scanning")
def commit_lines(prng: Prng) -> dict:
    """One to five lines of words, assignments, hexadecimal strings, repeated letters and random keys,
    with a minimum length and an entropy threshold that vary."""
    letters = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789+/_-."
    words = ["retries", "timeout", "password", "internationalization", "src/main/resources", "token", "x", "3"]
    separators = [" ", " = ", ": ", "=\"", "\" ", ", ", "(", ") ", "[", "]"]

    def piece() -> str:
        kind = prng.next_int(6)
        if kind == 0:
            return "".join("0123456789abcdef"[prng.next_int(16)] for _ in range(8 + prng.next_int(33)))
        if kind == 1:
            return "".join(letters[prng.next_int(len(letters))] for _ in range(1 + prng.next_int(40)))
        if kind == 2:
            return ["key_live_", "tok_"][prng.next_int(2)] + "".join(
                letters[prng.next_int(26)] for _ in range(prng.next_int(24)))
        if kind == 3:
            return letters[prng.next_int(26)] * (1 + prng.next_int(30))
        return words[prng.next_int(len(words))]

    lines = []
    for _ in range(1 + prng.next_int(5)):
        line = piece()
        for _ in range(prng.next_int(5)):
            line += separators[prng.next_int(len(separators))] + piece()
        lines.append(line)
    return {"lines": lines, "prefixes": ["key_live_", "tok_"][: prng.next_int(3)], "min_length": 1 + prng.next_int(24),
            "threshold": [3.0, 3.5, 3.8, 4.0, 4.5][prng.next_int(5)]}


@generator("agents/mutation-testing")
def small_program(prng: Prng) -> dict:
    """A straight-line program of 1 to 5 lines over two inputs, with comparisons, arithmetic (at most two
    multiplications) and choices, and 1 to 5 tests whose expected values are right, except that now and
    then one is wrong."""
    from topics.agents.mutation_testing import evaluate

    names = ["a", "b"]
    known = list(names)
    program = []
    products = 0

    def operand() -> str:
        return str(prng.next_int(13) - 2) if prng.next_int(3) == 0 else known[prng.next_int(len(known))]

    for index in range(1 + prng.next_int(5)):
        kind = prng.next_int(3)
        if kind == 0:
            line = [f"t{index}", operand(), ["<", "<=", ">", ">=", "==", "!="][prng.next_int(6)], operand()]
        elif kind == 1:
            op = ["+", "-", "*"][prng.next_int(3)]
            if op == "*":
                products += 1
                if products > 2:  # keep every value far inside 32 bits
                    op = "+"
            line = [f"t{index}", operand(), op, operand()]
        else:
            line = [f"t{index}", known[prng.next_int(len(known))], "?", operand(), operand()]
        program.append(line)
        known.append(f"t{index}")
    tests = []
    for _ in range(1 + prng.next_int(5)):
        args = [prng.next_int(13) - 2, prng.next_int(13) - 2]
        tests.append({"args": args, "expect": evaluate(program, names, args)})
    if prng.next_int(8) == 0:
        tests[prng.next_int(len(tests))]["expect"] += 1
    return {"inputs": names, "program": program, "tests": tests}
