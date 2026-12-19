"""Generators for the distributed and multi-agent topics of the tenth phase: quorum replication,
PBFT, MapReduce, the contract net, voting rules, capability tokens, HTN planning and log template
mining."""

import math

from algoviz import Prng

from . import generator

LETTERS = "ABCDEFGH"


def circle(labels: list[str], centre: bool = False) -> list[dict]:
    """Nodes spaced evenly round a circle, as layout hints; with `centre`, the last sits in the middle."""
    ring = len(labels) - 1 if centre else len(labels)
    nodes = []
    for k in range(ring):
        angle = 2 * math.pi * k / ring - math.pi / 2
        nodes.append({"label": labels[k], "x": round(0.5 + 0.4 * math.cos(angle), 3),
                      "y": round(0.5 + 0.4 * math.sin(angle), 3)})
    if centre:
        nodes.append({"label": labels[-1], "x": 0.5, "y": 0.5})
    return nodes


def subset(prng: Prng, items: list, count: int) -> list:
    """`count` of the items, in a random order."""
    pool = list(items)
    prng.shuffle(pool)
    return pool[:count]


@generator("systems/quorum-replication")
def quorum_script(prng: Prng) -> dict:
    """A ring of 4 to 6 replicas and a client, N of 2 or 3 with any R and W up to N, and 2 to 7
    operations. At most one replica is down at a time, and only targets that are up reply."""
    size = 4 + prng.next_int(3)
    labels = [LETTERS[k] for k in range(size)] + ["client"]
    edges = [[k, (k + 1) % size] for k in range(size)] + [[size, k] for k in range(size)]
    n = 2 + prng.next_int(2)
    down = -1
    ops = []
    for _ in range(2 + prng.next_int(6)):
        choice = prng.next_int(6)
        if choice == 0 and down < 0:
            down = prng.next_int(size)
            ops.append({"op": "down", "node": labels[down]})
            continue
        if choice == 1 and down >= 0:
            ops.append({"op": "up", "node": labels[down]})
            down = -1
            continue
        targets = [k for k in range(size) if k != down][:n]
        replies = [labels[k] for k in subset(prng, targets, prng.next_int(len(targets) + 1))]
        if choice % 2 == 0:
            ops.append({"op": "write", "value": prng.next_int(100), "replies": replies})
        else:
            ops.append({"op": "read", "replies": replies})
    return {
        "graph": {"directed": False, "nodes": circle(labels, centre=True), "edges": edges},
        "n": n,
        "r": 1 + prng.next_int(n),
        "w": 1 + prng.next_int(n),
        "initial": prng.next_int(100),
        "ops": ops,
    }


@generator("systems/pbft")
def pbft_replicas(prng: Prng) -> dict:
    """3f + 1 replicas for f of 1 or 2, fully connected, with up to f + 1 faulty ones, each telling
    every replica a, b or nothing."""
    f = 1 + prng.next_int(2)
    n = 3 * f + 1
    labels = [f"R{k}" for k in range(n)]
    edges = [[i, j] for i in range(n) for j in range(i + 1, n)]
    faulty = []
    for k in sorted(subset(prng, list(range(n)), prng.next_int(f + 2))):
        faulty.append({"replica": labels[k], "tells": [["a", "b", "-"][prng.next_int(3)] for _ in range(n)]})
    return {"graph": {"directed": False, "nodes": circle(labels), "edges": edges}, "f": f, "faulty": faulty}


@generator("systems/mapreduce")
def mapreduce_job(prng: Prng) -> dict:
    """1 to 4 documents of 1 to 8 words from a small vocabulary, 1 to 3 reducers, worker speeds of 1
    to 4, and the combiner and backup tasks each on or off."""
    vocabulary = ["the", "cat", "dog", "sat", "on", "a", "mat", "log", "ran", "bot"]
    documents = []
    for _ in range(1 + prng.next_int(4)):
        words = [vocabulary[prng.next_int(len(vocabulary))] for _ in range(1 + prng.next_int(8))]
        documents.append(" ".join(words))
    return {
        "documents": documents,
        "reducers": 1 + prng.next_int(3),
        "combiner": prng.next_int(2) == 0,
        "speeds": [1 + prng.next_int(4) for _ in documents],
        "backup": prng.next_int(2) == 0,
    }


@generator("agents/contract-net")
def contract_tasks(prng: Prng) -> dict:
    """2 to 4 workers with costs of 1 to 8 per unit for three kinds of task, or 0 for no skill, and
    sometimes claimed costs that differ from the real ones; every kind has a capable worker. 1 to 9
    tasks of size 1 to 5 and a capacity of 1 to 4 tasks per worker."""
    kinds = ["code", "docs", "test"]
    count = 2 + prng.next_int(3)
    costs = [[0 if prng.next_int(3) == 0 else 1 + prng.next_int(8) for _ in kinds] for _ in range(count)]
    for kind in range(len(kinds)):
        if all(cost[kind] == 0 for cost in costs):
            costs[prng.next_int(count)][kind] = 1 + prng.next_int(8)
    workers = []
    for w in range(count):
        worker = {"name": f"W{w + 1}", "cost": costs[w]}
        if prng.next_int(3) == 0:
            worker["claims"] = [0 if c == 0 else 1 + prng.next_int(8) for c in costs[w]]
        workers.append(worker)
    tasks = []
    for i in range(1 + prng.next_int(9)):
        tasks.append({"name": f"T{i + 1}", "kind": kinds[prng.next_int(len(kinds))], "size": 1 + prng.next_int(5)})
    nodes = [{"label": "manager", "x": 0.5, "y": 0.15}]
    for w in range(count):
        nodes.append({"label": f"W{w + 1}", "x": round(0.1 + 0.8 * w / (count - 1), 3), "y": 0.85})
    return {
        "graph": {"directed": False, "nodes": nodes, "edges": [[0, w + 1] for w in range(count)]},
        "kinds": kinds,
        "workers": workers,
        "capacity": 1 + prng.next_int(4),
        "tasks": tasks,
    }


@generator("agents/voting-rules")
def ballots(prng: Prng) -> dict:
    """2 to 5 candidates and 1 to 5 groups of 1 to 5 judges, each group with a full ranking; sometimes
    one candidate is named as a possible spoiler."""
    m = 2 + prng.next_int(4)
    candidates = [LETTERS[k] for k in range(m)]
    groups = []
    for _ in range(1 + prng.next_int(5)):
        ranking = list(candidates)
        prng.shuffle(ranking)
        groups.append({"count": 1 + prng.next_int(5), "ranking": "".join(ranking)})
    result = {"candidates": candidates, "ballots": groups}
    if prng.next_int(2) == 0:
        result["spoiler"] = candidates[prng.next_int(m)]
    return result


@generator("agents/capability-tokens")
def token(prng: Prng) -> dict:
    """A root key, 0 to 5 caveats added in turn by the service, an agent and a subagent (path
    prefixes, operations, expiry times, and now and then one the service does not know), and 1 to 3
    requests, some presenting the token with one caveat deleted."""
    paths = ["/", "/projects/", "/projects/docs/", "/projects/src/", "/secrets/"]
    files = ["/projects/docs/plan.txt", "/projects/src/main.c", "/secrets/key", "/readme"]
    ops = ["read", "write", "delete"]
    caveats = []
    holder = 0
    for _ in range(prng.next_int(6)):
        holder = min(2, holder + prng.next_int(2))
        kind = prng.next_int(7)
        if kind < 3:
            caveat = f"path {paths[prng.next_int(len(paths))]}"
        elif kind < 5:
            caveat = f"op {ops[prng.next_int(len(ops))]}"
        elif kind < 6:
            caveat = f"expires {prng.next_int(100)}"
        else:
            caveat = "region north"
        caveats.append({"by": ["service", "agent", "subagent"][holder], "caveat": caveat})
    requests = []
    for _ in range(1 + prng.next_int(3)):
        request = {"op": ops[prng.next_int(len(ops))], "path": files[prng.next_int(len(files))],
                   "time": prng.next_int(100)}
        if caveats and prng.next_int(4) == 0:
            request["drop"] = prng.next_int(len(caveats))
        requests.append(request)
    return {"root_key": prng.next_int(1 << 31), "id": f"tok-{prng.next_int(100)}", "caveats": caveats,
            "requests": requests}


@generator("game-search/htn-planning")
def town(prng: Prng) -> dict:
    """3 to 7 places at distinct points of a 40 by 6 grid, Manhattan distances, 2 or 3 of the places
    as stations, and random prices, walking limit and cash."""
    names = ["home", "cafe", "park", "shop", "gym", "bank", "office"]
    count = 3 + prng.next_int(5)
    points = subset(prng, [(x, y) for x in range(40) for y in range(6)], count)
    places = names[:count - 1] + ["office"]
    distance = [[abs(a[0] - b[0]) + abs(a[1] - b[1]) for b in points] for a in points]
    stations = sorted(subset(prng, list(range(count)), 2 + prng.next_int(min(2, count - 1))))
    start, goal = subset(prng, list(range(count)), 2)
    return {
        "places": places,
        "stations": [places[s] for s in stations],
        "distance": distance,
        "walk_limit": 1 + prng.next_int(6),
        "taxi_base": prng.next_int(4),
        "ticket_price": 2 + prng.next_int(11),
        "cash": prng.next_int(31),
        "start": places[start],
        "goal": places[goal],
    }


@generator("developer-tools/log-template-mining")
def log_lines(prng: Prng) -> dict:
    """1 to 12 lines of 1 to 6 tokens, drawn from a few line shapes with variable fields so that
    templates exist, plus some random tokens; a depth of 1 or 2 and a threshold of 0 to 100."""
    shapes = [
        ["user", "#name", "logged", "#inout"],
        ["connected", "to", "#node", "in", "#num", "ms"],
        ["#num", "requests", "queued"],
        ["disk", "usage", "at", "#num", "percent"],
        ["job", "#name", "failed"],
    ]
    fields = {
        "#name": ["alice", "bob", "carol", "dave"],
        "#inout": ["in", "out"],
        "#node": ["node-1", "node-2", "node-7"],
        "#num": ["3", "12", "45", "8"],
    }
    words = ["error", "ok", "retry", "sync", "x1", "done"]
    lines = []
    for _ in range(1 + prng.next_int(12)):
        if prng.next_int(4) == 0:
            tokens = [words[prng.next_int(len(words))] for _ in range(1 + prng.next_int(6))]
        else:
            shape = shapes[prng.next_int(len(shapes))]
            tokens = [fields[part][prng.next_int(len(fields[part]))] if part in fields else part for part in shape]
        lines.append(" ".join(tokens))
    return {"depth": 1 + prng.next_int(2), "threshold": prng.next_int(101), "lines": lines}
