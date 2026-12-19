from algoviz import Prng

from . import generator


def pick(prng: Prng, items: list):
    return items[prng.next_int(len(items))]


@generator("agents/sequential-testing")
def systems_task_by_task(prng: Prng) -> dict:
    """Two systems of any skill, a margin from just over a coin toss to near certainty, the usual and
    some unusual error rates, and a limit that is often reached; one run in three repeats a short
    experiment and peeks at it."""
    return {"mode": "peeking" if prng.next_int(3) == 0 else "sequential", "limit": 1 + prng.next_int(80),
            "skill_a": prng.next_int(101), "skill_b": prng.next_int(101), "luck": prng.next_int(41),
            "experiments": 1 + prng.next_int(25), "margin": 55 + prng.next_int(41),
            "alpha": pick(prng, [1, 5, 5, 10, 20]), "beta": pick(prng, [5, 10, 20, 20, 30]),
            "seed": prng.next_int(1_000_000)}


@generator("agents/false-discovery-control")
def many_metrics(prng: Prng) -> dict:
    """One to twenty metrics, any of them really changed, with p-values either simulated from up to 120
    tasks or given outright, anywhere from 0 to 1 and often equal to each other or right on a line."""
    m = 1 + prng.next_int(20)
    given = []
    if prng.next_int(3) == 0:
        given = [pick(prng, [0, 1, 25, 50, 100, 250, 500, 10000, prng.next_int(600), prng.next_int(10001)])
                 for _ in range(m)]
    return {"alpha": pick(prng, [1, 5, 5, 10, 25]), "tasks": prng.next_int(121), "skill": prng.next_int(101),
            "lift": prng.next_int(41), "luck": prng.next_int(41), "seed": prng.next_int(1_000_000),
            "real": [1 if prng.next_int(3) == 0 else 0 for _ in range(m)], "given": given,
            "plane": {"x_min": 0, "x_max": m + 1, "y_min": 0, "y_max": pick(prng, [12, 30, 100]),
                      "x_label": "rank of the p-value", "y_label": "p-value (%)"}}


@generator("agents/item-response-theory")
def pass_fail_matrix(prng: Prng) -> dict:
    """One to eight systems on one to twelve tasks. Each cell is a pass, a fail or, sometimes, not run;
    rows and columns that are all passes, all fails or wholly empty turn up often in the small ones."""
    systems = 1 + prng.next_int(8)
    tasks = 1 + prng.next_int(12)
    gaps = prng.next_int(4)  # how many cells in ten were not run
    lean = 2 + prng.next_int(7)  # how many of the rest in ten are passes
    matrix = []
    for _ in range(systems):
        row = ""
        for _ in range(tasks):
            if prng.next_int(10) < gaps:
                row += "."
            else:
                row += "1" if prng.next_int(10) < lean else "0"
        matrix.append(row)
    return {"systems": [f"system {'ABCDEFGH'[s]}" for s in range(systems)], "matrix": matrix}


@generator("agents/contamination-check")
def corpus_and_benchmark(prng: Prng) -> dict:
    """Up to five documents and six items over a vocabulary of a dozen words, so that short runs repeat
    by chance; some items are cut out of a document, some of those with a word changed; n from 1 to 8,
    often longer than an item; any threshold; a table of 1 to 24 buckets."""
    vocabulary = ["the", "a", "of", "sum", "list", "sort", "first", "ten", "how", "many", "are", "left"]
    canary = pick(prng, ["", "c4n4ry", "left"])
    corpus = []
    for _ in range(1 + prng.next_int(5)):
        words = [pick(prng, vocabulary) for _ in range(3 + prng.next_int(12))]
        if canary != "" and prng.next_int(4) == 0:
            words.insert(prng.next_int(len(words) + 1), canary)
        corpus.append(" ".join(words))
    items = []
    for _ in range(1 + prng.next_int(6)):
        kind = prng.next_int(3)
        if kind == 0:
            words = [pick(prng, vocabulary) for _ in range(1 + prng.next_int(12))]
            origin = "new"
        else:
            source = pick(prng, corpus).split(" ")
            start = prng.next_int(len(source))
            words = source[start:start + 2 + prng.next_int(10)]
            origin = "copied"
            if kind == 2:
                words[prng.next_int(len(words))] = pick(prng, vocabulary)
                origin = "reworded"
        items.append({"text": " ".join(words), "origin": origin, "passed": prng.next_int(2)})
    return {"n": 1 + prng.next_int(8), "threshold": pick(prng, [0, 1, 25, 50, 50, 75, 100]),
            "buckets": 1 + prng.next_int(24), "canary": canary, "corpus": corpus, "items": items}


@generator("agents/reflexion")
def task_with_pitfalls(prng: Prng) -> dict:
    """One to six steps whose pitfalls pull anywhere from never to always, with or without a memory, a
    memory of any size down to one lesson, an evaluator that is right, sometimes wrong or always
    wrong, and few or many attempts."""
    steps = [{"name": f"step {k + 1}", "pitfall": f"pitfall {k + 1}",
              "pull": pick(prng, [0, 0, 100, prng.next_int(101), prng.next_int(101)])}
             for k in range(1 + prng.next_int(6))]
    return {"mode": "blind" if prng.next_int(4) == 0 else "lessons", "capacity": pick(prng, [0, 0, 1, 2, 3, 4]),
            "evaluator_error": pick(prng, [0, 0, 20, 50, 100]), "max_attempts": 1 + prng.next_int(8),
            "episodes": 1 + prng.next_int(30), "seed": prng.next_int(1_000_000), "steps": steps}


@generator("agents/hedged-requests")
def requests_to_a_service(prng: Prng) -> dict:
    """Up to 120 requests to a service whose fast and slow ranges may touch or lie far apart, slow from
    never to a third of the time, hedged after a percentile, after a fixed delay, at once or not at
    all, with or without a slow period, and a timeline that some answers run off the end of."""
    n = 1 + prng.next_int(120)
    fast_from = 1 + prng.next_int(20)
    slow_from = 50 + prng.next_int(100)
    period_from = prng.next_int(n + 1)
    period = prng.next_int(n) if prng.next_int(3) == 0 else 0
    return {"requests": n,
            "service": {"fast_from": fast_from, "fast_to": fast_from + prng.next_int(41), "slow_from": slow_from,
                        "slow_to": slow_from + prng.next_int(151), "slow_percent": prng.next_int(31)},
            "hedge_percentile": pick(prng, [0, 0, 50, 90, 95, 99, 100]),
            "hedge_delay": pick(prng, [-1, -1, 0, 10, 30, 60]),
            "slow_period_from": period_from, "slow_period_to": min(period_from + period, n),
            "detail_from": prng.next_int(n),
            "plane": {"x_min": 0, "x_max": pick(prng, [120, 240, 400]), "y_min": 0, "y_max": 11,
                      "x_label": "milliseconds", "y_label": "request"},
            "seed": prng.next_int(1_000_000)}


@generator("language-models/semantic-cache")
def questions_over_time(prng: Prng) -> dict:
    """One to eight questions of up to six words from a vocabulary of eight, so that many overlap, some
    repeat exactly and a few are empty; answers that change now and then; any threshold; with or
    without a time to live."""
    vocabulary = ["list", "delete", "the", "files", "in", "reports", "2023", "2024"]
    requests = []
    now = 0
    for _ in range(1 + prng.next_int(8)):
        now += prng.next_int(15)
        if requests and prng.next_int(4) == 0:
            question = pick(prng, requests)["question"]
        else:
            question = " ".join(pick(prng, vocabulary) for _ in range(prng.next_int(7)))
        requests.append({"at": now, "question": question, "answer": pick(prng, ["yes", "no", "12 files", "none"])})
    return {"threshold": pick(prng, [0, 1, 50, 70, 75, 90, 100, prng.next_int(101)]), "ttl": pick(prng, [0, 0, 5, 20]),
            "requests": requests}


@generator("agents/workspace-snapshots")
def scripted_steps(prng: Prng) -> dict:
    """A workspace of one to three directories, some with a directory inside, and up to eight steps:
    writes of one file, of several or of all of them, messages, and rewinds to any snapshot taken so
    far, keeping the abandoned attempt or not."""
    paths: list[str] = []
    children = []
    for d in range(1 + prng.next_int(3)):
        files = [{"name": f"f{d}{k}"} for k in range(1 + prng.next_int(3))]
        paths += [f"d{d}/{file['name']}" for file in files]
        if prng.next_int(3) == 0:
            inner = [{"name": f"g{d}{k}"} for k in range(1 + prng.next_int(2))]
            paths += [f"d{d}/in{d}/{file['name']}" for file in inner]
            files.append({"name": f"in{d}", "children": inner})
        children.append({"name": f"d{d}", "children": files})
    if prng.next_int(2) == 0:
        children.append({"name": "top"})
        paths.append("top")
    steps = []
    snapshots = 0  # taken so far
    changed = True  # is the workspace different from every snapshot?
    for k in range(1 + prng.next_int(8)):
        kind = prng.next_int(6)
        if kind == 0 and snapshots > 0:
            keep = prng.next_int(2) == 0
            steps.append({"do": "rewind", "to": prng.next_int(snapshots), "keep": keep})
            if keep and changed:
                snapshots += 1
            changed = False
            continue
        if changed:
            snapshots += 1
            changed = False
        if kind == 1:
            steps.append({"do": "send", "text": f"message {k + 1}"})
            continue
        if kind == 2:
            written = list(paths)
        else:
            written = []
            for _ in range(1 + prng.next_int(3)):
                path = pick(prng, paths)
                if path not in written:
                    written.append(path)
        steps.append({"do": "write", "what": f"change {k + 1}", "paths": written})
        changed = True
    return {"workspace": {"name": "/", "children": children}, "steps": steps}
