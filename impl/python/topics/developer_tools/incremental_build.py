"""Incremental build: after an edit, rebuild only what the edit can have changed. Each target's inputs
are its own source and the outputs of the targets it depends on. Walk the targets in dependency order;
if the hash of a target's inputs is the one recorded at the last build, its old output is still right (a
cache hit), otherwise it is rebuilt. A rebuilt target whose output comes out the same as before changes
nothing for the targets after it: the early cut-off. The compiler is a stand-in that hashes the source
without its comments."""

from algoviz import TracedGraph, TracedGrid, Tracer

KEY_WAS, KEY_IS, OUTPUT_WAS, OUTPUT_IS = 0, 1, 2, 3  # the columns of the table of hashes


def fnv1a(text: str) -> int:
    """32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits."""
    h = 2166136261
    for ch in text:
        h ^= ord(ch)
        h = (h * 16777619) % 4294967296
    return h


def fold16(h: int) -> int:
    """Fold a 32-bit hash to 16 bits by xoring its two halves, so that four hex digits show it."""
    return (h >> 16) ^ (h % 65536)


def hex4(h: int) -> str:
    """A 16-bit hash as four hexadecimal digits."""
    digits = "0123456789abcdef"
    out = ""
    for shift in range(12, -4, -4):
        out += digits[(h >> shift) % 16]
    return out


def without_comment(source: str) -> str:
    """The source as the compiler sees it: without a comment that starts at "#" or the spaces before it."""
    end = source.find("#")
    if end < 0:
        end = len(source)
    while end > 0 and source[end - 1] == " ":
        end -= 1
    return source[:end]


def input_hash(source: str, inputs: list[int]) -> int:
    """The hash of everything a target is built from: its source, byte for byte, and its inputs' outputs."""
    text = source
    for output in inputs:
        text += "|" + hex4(output)
    return fold16(fnv1a(text))


def compile_target(source: str, inputs: list[int]) -> int:
    """Stand-in for the compiler. The output, here just its hash, depends on the source without its
    comments and on the outputs of the inputs."""
    text = "out:" + without_comment(source)
    for output in inputs:
        text += "|" + hex4(output)
    return fold16(fnv1a(text))


def build_order(targets: int, needs: list[list[int]]) -> list[int]:
    """A topological order of the targets: every target comes after the targets it depends on."""
    waiting = [len(needs[v]) for v in range(targets)]  # how many of its inputs are not yet in the order
    order = [v for v in range(targets) if waiting[v] == 0]
    done = 0
    while done < len(order):
        u = order[done]
        done += 1
        for v in range(targets):
            if u in needs[v]:
                waiting[v] -= 1
                if waiting[v] == 0:
                    order.append(v)
    return order


def full_build(order: list[int], needs: list[list[int]], sources: list[str]) -> tuple[list[int], list[int]]:
    """Build every target. Return the input hash and the output hash recorded for each."""
    keys = [0] * len(sources)
    outputs = [0] * len(sources)
    for v in order:
        inputs = [outputs[u] for u in needs[v]]
        keys[v] = input_hash(sources[v], inputs)
        outputs[v] = compile_target(sources[v], inputs)
    return keys, outputs


def incremental_build(g: TracedGraph, table: TracedGrid, order: list[int], needs: list[list[int]], sources: list[str],
                      old_keys: list[int], old_outputs: list[int], edited: int, by_timestamp: bool) -> tuple[list[bool], list[int]]:
    """Bring every target up to date after an edit to the source of target `edited`. Return which
    targets were rebuilt and the output hash of each. With `by_timestamp` the rule is the older one:
    rebuild a target if its source or any of its inputs is newer than its output."""
    n = len(sources)
    rebuilt = [False] * n
    outputs = list(old_outputs)
    for v in order:
        g.mark_node(v, "active")
        inputs: list[int] = []
        newer = v == edited  # is something this target is built from newer than its output?
        for u in needs[v]:
            g.inspect(u, v)
            inputs.append(outputs[u])
            if rebuilt[u]:
                newer = True
        key = input_hash(sources[v], inputs)
        table.set_text(v, KEY_IS, hex4(key))
        stale = newer if by_timestamp else key != old_keys[v]
        if not stale:
            table.set_text(v, OUTPUT_IS, hex4(outputs[v]))
            g.mark_node(v, "done")  # a cache hit: the output of the last build is reused
            continue
        rebuilt[v] = True
        outputs[v] = compile_target(sources[v], inputs)
        table.set_text(v, OUTPUT_IS, hex4(outputs[v]))
        if outputs[v] == old_outputs[v]:
            table.mark(v, OUTPUT_IS, "pivot")
            g.mark_node(v, "pivot")  # rebuilt, but nothing after it can tell
        else:
            table.mark(v, OUTPUT_IS, "frontier")
            g.mark_node(v, "frontier")
    return rebuilt, outputs


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "Being checked")
    t.legend("done", "Cache hit: not rebuilt")
    t.legend("frontier", "Rebuilt")
    t.legend("pivot", "Rebuilt, output unchanged")
    t.legend("target", "Edited")
    g = t.graph("targets", input["graph"])
    n = g.size()
    names = [g.label(v) for v in range(n)]
    needs: list[list[int]] = [[] for _ in range(n)]  # the targets each target depends on
    for u, v, _ in g.edges():
        needs[v].append(u)
    sources = list(input["sources"])
    costs = input["costs"]
    order = build_order(n, needs)
    old_keys, old_outputs = full_build(order, needs, sources)
    table = t.table("hashes", names, ["inputs were", "inputs are", "output was", "output is"])
    for v in range(n):
        table.set_text(v, KEY_WAS, hex4(old_keys[v]))
        table.set_text(v, OUTPUT_WAS, hex4(old_outputs[v]))
    edit = input["edit"]
    edited = edit["target"]
    sources[edited] = edit["source"]
    table.mark(edited, KEY_WAS, "target")
    t.note(f"The source of {names[edited]} is edited to: {edit['source']}")
    by_timestamp = input["rule"] == "timestamp"
    rebuilt, outputs = incremental_build(g, table, order, needs, sources, old_keys, old_outputs, edited, by_timestamp)
    work = sum(costs[v] for v in range(n) if rebuilt[v])
    count = sum(1 for v in range(n) if rebuilt[v])
    t.set("targets rebuilt", f"{count} of {n}")
    t.set("seconds of work", f"{work} of {sum(costs)}")
    if by_timestamp and outputs == old_outputs:
        t.note(f"By timestamps {count} of {n} targets were rebuilt, and every output came out as it was")
    elif count == n:
        t.note(f"Every target is built from {names[edited]}, directly or through others, so all {n} are rebuilt: "
               "nothing is saved")
    elif count == 1 and outputs == old_outputs:
        t.note(f"{names[edited]} was rebuilt and its output did not change, so the build stops there: "
               f"1 of {n} targets, {work} of {sum(costs)} seconds")
    else:
        t.note(f"{count} of {n} targets were rebuilt, {work} of {sum(costs)} seconds; the rest were cache hits")
