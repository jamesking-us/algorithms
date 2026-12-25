"""The complexity lab: run topics on inputs of growing size and count what they do.

`catalog/lab.json` lists the experiments. Each one names a generator (below) that builds an input
of a given size and shape, the topics to run on it, and the measures: weighted sums of trace
operations. `extra` adds fixed fields to one topic's inputs, for topics that take a parameter. The Python implementations are run in-process with a tracer that only counts, so a
few hundred runs take seconds. The result is one JSON file the site's lab page draws.

The site runs the same experiments in the browser, on the TypeScript: `web/site/src/lib/arena.ts`
has the same generators, and a test there holds its counts to the ones made here. Change both together.
`with_n` and `repeated` in `catalog/lab.json` are for the site alone, which sets a topic's stated
complexity beside its counts: the letters that grow in step with n, and what the stated cost is for
one of when a run does n of them.
"""

from __future__ import annotations

import importlib
import json
import sys
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "impl" / "python"))

from algoviz import Prng, Tracer  # noqa: E402


class Counting:
    """Stands in for the trace file: counts each operation and keeps nothing."""

    def __init__(self) -> None:
        self.ops: Counter = Counter()

    def write(self, text: str) -> None:
        for line in text.splitlines():
            if line:
                self.ops[json.loads(line)["op"]] += 1


def shuffled(values: list, prng: Prng) -> list:
    values = list(values)
    for i in range(len(values) - 1, 0, -1):
        j = prng.next_int(i + 1)
        values[i], values[j] = values[j], values[i]
    return values


def values(n: int, shape: str, prng: Prng) -> dict:
    """An array to sort. Values stay below 4n so the counting and radix sorts get keys of a fair size."""
    if shape == "few-distinct":
        return {"values": [10 * (1 + prng.next_int(4)) for _ in range(n)]}
    data = [prng.next_int(4 * n) for _ in range(n)]
    if shape == "sorted":
        data.sort()
    elif shape == "reversed":
        data.sort(reverse=True)
    elif shape == "nearly-sorted":
        data.sort()
        for _ in range(max(1, n // 8)):
            i = prng.next_int(n - 1)
            data[i], data[i + 1] = data[i + 1], data[i]
    elif shape == "smallest-last":
        data.sort()
        data = data[1:] + data[:1]
    elif shape == "four-runs":
        run = -(-n // 4)
        data = [value for start in range(0, n, run) for value in sorted(data[start:start + run])]
    elif shape == "organ-pipe":
        data.sort()
        data = data[0::2] + data[1::2][::-1]
    return {"values": data}


def search(n: int, shape: str, prng: Prng) -> dict:
    """Sorted distinct keys and a target. Even keys are left out, so an absent target can sit between two keys."""
    if shape.startswith("bunched"):
        keys = [2 * i * i + 1 for i in range(n)]  # most keys are far apart at the top and crowded at the bottom
    else:
        keys = [4 * i + 1 + 2 * prng.next_int(2) for i in range(n)]
    target = keys[prng.next_int(n)]
    if shape.endswith("absent"):
        target += 1
    return {"values": keys, "target": target}


def inserts(n: int, shape: str, prng: Prng) -> dict:
    keys = list(range(1, n + 1))
    if shape == "random":
        keys = shuffled(keys, prng)
    # The seed is for trees that make random choices of their own; the others ignore it.
    return {"seed": 1 + prng.next_int(1000), "operations": [["insert", key] for key in keys]}


def match(n: int, shape: str, prng: Prng) -> dict:
    """A text of n letters and a pattern a quarter as long."""
    m = max(2, n // 4)
    if shape == "last-differs":
        return {"text": "A" * n, "pattern": "A" * (m - 1) + "B"}
    if shape == "first-differs":
        return {"text": "A" * n, "pattern": "B" + "A" * (m - 1)}
    if shape == "all-same":
        return {"text": "A" * n, "pattern": "A" * m}
    text = "".join("ACGT"[prng.next_int(4)] for _ in range(n))
    if shape == "strangers":
        return {"text": text, "pattern": "".join("WXYZ"[prng.next_int(4)] for _ in range(m))}
    start = prng.next_int(n - m + 1)
    return {"text": text, "pattern": text[start:start + m]}


GENERATORS = {"values": values, "search": search, "inserts": inserts, "match": match}


def count(topic_id: str, data: dict) -> Counter:
    sink = Counting()
    module = importlib.import_module("topics." + topic_id.replace("/", ".").replace("-", "_"))
    module.run(data, Tracer(sink))
    return sink.ops


def measure(lab: dict, titles: dict) -> dict:
    """Run one experiment. Topics that are not in the catalog yet are left out."""
    generate = GENERATORS[lab["generator"]]
    series = []
    for topic_id in lab["topics"]:
        if topic_id not in titles:
            continue
        counts = {}
        for shape in lab["shapes"]:
            rows = {m["id"]: [] for m in lab["measures"]}
            for n in lab["sizes"]:
                totals = Counter()
                for trial in range(lab["trials"]):
                    # The seed depends on the size and trial only, so every topic gets the same inputs.
                    prng = Prng(1000 * n + trial)
                    data = {**generate(n, shape["id"], prng), **lab.get("extra", {}).get(topic_id, {})}
                    totals.update(count(topic_id, data))
                for m in lab["measures"]:
                    total = sum(weight * totals[op] for op, weight in m["ops"].items())
                    rows[m["id"]].append(round(total / lab["trials"], 2))
            counts[shape["id"]] = rows
        series.append({"topic": topic_id, "title": titles[topic_id], "counts": counts})
    return {
        "id": lab["id"],
        "title": lab["title"],
        "about": lab["about"],
        "sizes": lab["sizes"],
        "trials": lab["trials"],
        "shapes": lab["shapes"],
        "measures": [{"id": m["id"], "title": m["title"]} for m in lab["measures"]],
        "shown": [t for t in lab["shown"] if t in titles],
        "series": series,
    }


def build(titles: dict) -> list:
    """Every experiment in catalog/lab.json. `titles` maps topic id to title for the topics that exist."""
    labs = json.loads((ROOT / "catalog" / "lab.json").read_text(encoding="utf-8"))
    return [measure(lab, titles) for lab in labs]
