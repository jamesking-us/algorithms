from algoviz import Prng

from . import generator


def pick(prng: Prng, items: list):
    return items[prng.next_int(len(items))]


@generator("agents/tree-of-thoughts")
def word_ladder(prng: Prng) -> dict:
    """Four to fourteen distinct three-letter words over a small alphabet, so that many are one letter
    apart, a start and a target among them, and a beam that is often too narrow or too shallow."""
    letters = "abc" if prng.next_int(2) == 0 else "abcd"
    words: list[str] = []
    wanted = 4 + prng.next_int(11)
    while len(words) < wanted:
        word = "".join(letters[prng.next_int(len(letters))] for _ in range(3))
        if word not in words:
            words.append(word)
    start = prng.next_int(len(words))
    target = (start + 1 + prng.next_int(len(words) - 1)) % len(words)
    return {"words": words, "start": words[start], "target": words[target], "width": 1 + prng.next_int(4),
            "branch": 1 + prng.next_int(4), "depth": 1 + prng.next_int(6),
            "noise": pick(prng, [0, 0, 5, 12, 25]), "seed": prng.next_int(1_000_000)}


@generator("agents/agent-memory")
def memories_and_queries(prng: Prng) -> dict:
    """Up to fourteen events at times that never go back, storing records with up to three keywords or
    asking with up to three (sometimes none, sometimes one twice), into a store of one to six records."""
    vocabulary = ["food", "work", "music", "travel", "health", "money"]
    events = []
    time = 0
    for k in range(1 + prng.next_int(14)):
        time += prng.next_int(12)
        if k == 0 or prng.next_int(3) != 0:
            keywords = [word for word in vocabulary if prng.next_int(3) == 0][:3]
            events.append({"time": time, "kind": "store", "text": f"note {k + 1}", "importance": 1 + prng.next_int(10),
                           "keywords": keywords})
        else:
            keywords = [pick(prng, vocabulary) for _ in range(prng.next_int(4))]
            events.append({"time": time, "kind": "recall", "text": f"question {k + 1}", "importance": 0,
                           "keywords": keywords})
    return {"weights": [prng.next_int(4), prng.next_int(4), prng.next_int(4)], "decay": 1 + prng.next_int(40),
            "k": 1 + prng.next_int(4), "capacity": 1 + prng.next_int(6), "events": events}


def json_value(prng: Prng, depth: int) -> str:
    """The text of a random JSON value: strings with escapes, numbers of every shape, literals, and
    arrays and objects nested up to two deep."""
    kind = prng.next_int(8 if depth < 2 else 6)
    if kind <= 1:
        pieces = ["a", "b", "x y", "\\\"", "\\\\", "\\n", "\\u00e9", "{", "]", ",", ":", "7", "/"]
        return "\"" + "".join(pick(prng, pieces) for _ in range(prng.next_int(4))) + "\""
    if kind <= 3:
        text = pick(prng, ["", "-"]) + pick(prng, ["0", "7", "12", "305"])
        if prng.next_int(3) == 0:
            text += "." + pick(prng, ["5", "25", "0"])
        if prng.next_int(4) == 0:
            text += pick(prng, ["e", "E"]) + pick(prng, ["", "+", "-"]) + pick(prng, ["2", "10"])
        return text
    if kind <= 5:
        return pick(prng, ["true", "false", "null"])
    gap = pick(prng, ["", " "])
    if kind == 6:
        return "[" + ("," + gap).join(json_value(prng, depth + 1) for _ in range(prng.next_int(3))) + "]"
    return "{" + ("," + gap).join(f"\"{pick(prng, ['k', 'id', 'n'])}\":{gap}{json_value(prng, depth + 1)}"
                                  for _ in range(prng.next_int(3))) + "}"


@generator("agents/streaming-json-parser")
def streamed_arguments(prng: Prng) -> dict:
    """An arguments object of up to four fields cut into fragments at random places. Half the time it
    is left whole; otherwise it is cut short, or one character is replaced, removed or added, which
    usually makes it malformed somewhere. The announced fields may miss a key or name one never sent."""
    keys = ["path", "line", "text", "all", "mode"]
    prng.shuffle(keys)
    keys = keys[:prng.next_int(5)]
    if keys and prng.next_int(6) == 0:
        keys.append(keys[0])  # a duplicate key: the later value wins
    gap = pick(prng, ["", " "])
    text = "{" + ("," + gap).join(f"\"{key}\":{gap}{json_value(prng, 0)}" for key in keys) + "}"
    damage = prng.next_int(8)
    if damage == 0 or damage == 1:
        text = text[:prng.next_int(len(text) + 1)]
    elif damage == 2:
        at = prng.next_int(len(text))
        text = text[:at] + pick(prng, ["\"", ",", "}", "]", "x", "T", "0", ".", "\\", " ", ":", "e", "-"]) + text[at + 1:]
    elif damage == 3:
        at = prng.next_int(len(text))
        text = text[:at] + text[at + 1:]
    elif damage == 4:
        at = prng.next_int(len(text) + 1)
        text = text[:at] + pick(prng, ["\"", ",", "}", "{", "[", "x", "1", " ", "tru"]) + text[at:]
    fragments = []
    while text != "":
        size = 1 + prng.next_int(min(len(text), 12))
        fragments.append(text[:size])
        text = text[size:]
    fields = sorted(set(keys))
    if fields and prng.next_int(3) == 0:
        fields.pop(prng.next_int(len(fields)))
    if prng.next_int(4) == 0:
        fields.append("extra")
    return {"fields": fields, "fragments": fragments}


@generator("agents/circuit-breaker")
def flaky_calls(prng: Prng) -> dict:
    """Five to thirty steps of a tool that goes down for stretches and may fail at random while up, in
    front of a breaker with a threshold of 0 (no breaker) to 4 and a cool-down of 0 to 5."""
    health = []
    up = prng.next_int(3) != 0
    steps = 5 + prng.next_int(26)
    while len(health) < steps:
        for _ in range(1 + prng.next_int(7)):
            if len(health) < steps:
                health.append(1 if up else 0)
        up = not up
    return {"health": health, "threshold": prng.next_int(5), "cooldown": prng.next_int(6), "timeout": 1 + prng.next_int(9),
            "flake": pick(prng, [0, 0, 10, 30, 60]), "seed": prng.next_int(1_000_000)}


@generator("agents/idempotency-keys")
def retried_requests(prng: Prng) -> dict:
    """Up to ten attempts at up to four operations, at times that never go back, with no key or one of
    three (so keys are reused, sometimes with another amount), replies lost half the time, and a short
    time to live so that some keys expire between attempts."""
    attempts = []
    time = 0
    for _ in range(1 + prng.next_int(10)):
        time += prng.next_int(7)
        attempts.append({"time": time, "op": 1 + prng.next_int(4), "key": pick(prng, ["", "k1", "k1", "k2", "k3"]),
                         "amount": pick(prng, [20, 20, 50, 70]), "lost": prng.next_int(2) == 0})
    return {"work": prng.next_int(5), "ttl": 1 + prng.next_int(15), "attempts": attempts}


@generator("agents/work-stealing")
def queued_tasks(prng: Prng) -> dict:
    """One to four workers and up to twelve tasks of 1 to 4 time units. Some tasks start in a worker's
    queue; each of the others is spawned by one earlier task."""
    workers = 1 + prng.next_int(4)
    count = 1 + prng.next_int(12)
    queues: list[list[int]] = [[] for _ in range(workers)]
    spawns: list[list[int]] = [[] for _ in range(count)]
    favourite = prng.next_int(workers)
    for task in range(count):
        if task == 0 or prng.next_int(3) == 0:
            queues[favourite if prng.next_int(2) == 0 else prng.next_int(workers)].append(task)
        else:
            spawns[prng.next_int(task)].append(task)
    return {"durations": [1 + prng.next_int(4) for _ in range(count)], "spawns": spawns, "queues": queues,
            "seed": prng.next_int(1_000_000)}


@generator("agents/file-leases")
def claims_and_writes(prng: Prng) -> dict:
    """One to three agents and one or two files, with up to fourteen actions at times that never go
    back: claims, heartbeats, writes and releases, many of them by an agent that does not hold the
    lease or holds one that has run out."""
    agents = ["A", "B", "C"][:1 + prng.next_int(3)]
    files = ["plan.md", "main.py"][:1 + prng.next_int(2)]
    events = []
    time = 0
    for _ in range(1 + prng.next_int(14)):
        time += prng.next_int(4)
        events.append({"time": time, "agent": prng.next_int(len(agents)), "file": prng.next_int(len(files)),
                       "action": pick(prng, ["claim", "claim", "renew", "write", "write", "release"]),
                       "add": 1 + prng.next_int(9)})
    return {"agents": agents, "files": files, "content": [10 * (1 + prng.next_int(5)) for _ in files],
            "ttl": 1 + prng.next_int(6), "fencing": prng.next_int(3) != 0, "until": time + prng.next_int(8),
            "events": events}


@generator("agents/paired-bootstrap")
def two_systems(prng: Prng) -> dict:
    """An eval of 1 to 60 tasks, two skills anywhere from 0 to 100, paired or not, and up to 120
    resamples into bars 1, 3 or 5 tasks wide that start somewhere below zero, so that some differences
    fall off either end."""
    width = pick(prng, [1, 1, 3, 5])
    return {"tasks": 1 + prng.next_int(60), "skill_a": prng.next_int(101), "skill_b": prng.next_int(101),
            "luck": prng.next_int(31), "paired": prng.next_int(3) != 0, "resamples": 1 + prng.next_int(120),
            "low": -(prng.next_int(17) * width + width // 2), "bin": width, "seed": prng.next_int(1_000_000)}


@generator("agents/saga-compensation")
def steps_and_failures(prng: Prng) -> dict:
    """One to six steps, one in five with no compensation, a failure at any step or none, and
    compensations whose first attempts fail or lose their reply, sometimes more often than the saga is
    willing to retry."""
    count = 1 + prng.next_int(6)
    steps = []
    for s in range(count):
        undo = "" if prng.next_int(5) == 0 else f"undo step {s + 1}"
        fails = [pick(prng, ["error", "lost"]) for _ in range(prng.next_int(4))] if prng.next_int(2) == 0 else []
        steps.append({"name": f"step {s + 1}", "undo": undo, "undo_fails": fails})
    return {"steps": steps, "fail_at": prng.next_int(count + 1) - 1, "max_tries": 1 + prng.next_int(3)}
