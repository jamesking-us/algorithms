import math

from algoviz import Prng

from . import generator

LETTERS = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"


@generator("game-search/sprague-grundy")
def subtraction_game(prng: Prng) -> dict:
    """One to four distinct move sizes up to 6, and one to four heaps of up to 15 counters."""
    moves = sorted({1 + prng.next_int(6) for _ in range(1 + prng.next_int(4))})
    heaps = [prng.next_int(16) for _ in range(1 + prng.next_int(4))]
    return {"moves": moves, "heaps": heaps}


@generator("game-search/retrograde-analysis")
def game_graph(prng: Prng) -> dict:
    """Two to ten positions with random moves between them: some end positions, cycles and draws."""
    count = 2 + prng.next_int(9)
    nodes = [{"label": LETTERS[i], "x": round(prng.next_double(), 3), "y": round(prng.next_double(), 3)} for i in range(count)]
    edges = []
    for _ in range(prng.next_int(2 * count + 1)):
        u, v = prng.next_int(count), prng.next_int(count)
        if u != v and [u, v] not in edges:
            edges.append([u, v])
    return {"graph": {"directed": True, "nodes": nodes, "edges": edges}}


@generator("game-search/td-learning")
def random_walk(prng: Prng) -> dict:
    """A chain of three to seven states, one or two learning rates and up to 30 episodes."""
    n = 3 + prng.next_int(5)
    labels = ["0"] + [LETTERS[i] for i in range(n)] + ["1"]
    nodes = [{"label": label, "x": round(0.04 + i * 0.92 / (n + 1), 3), "y": 0.5} for i, label in enumerate(labels)]
    chain = {"directed": False, "nodes": nodes, "edges": [[i, i + 1] for i in range(n + 1)]}
    choices = [0.05, 0.1, 0.2, 0.3, 0.5, 1.0]
    rates = [choices[prng.next_int(len(choices))] for _ in range(1 + prng.next_int(2))]
    episodes = 1 + prng.next_int(30)
    return {
        "chain": chain,
        "rates": rates,
        "episodes": episodes,
        "shown": 1 + prng.next_int(min(2, episodes)),
        "every": 1 + prng.next_int(10),
        "seed": prng.next_int(1_000_000),
    }


def random_towers(prng: Prng, blocks: list[str]) -> list[list[str]]:
    """The blocks in a random order, cut into towers at random."""
    order = list(blocks)
    prng.shuffle(order)
    towers = [[order[0]]]
    for block in order[1:]:
        if prng.next_int(2) == 0:
            towers[-1].append(block)
        else:
            towers.append([block])
    return towers


@generator("game-search/strips-planning")
def blocks_problem(prng: Prng) -> dict:
    """Two or three blocks, a random start, and one to three facts of another random arrangement as the goal."""
    blocks = list("ABC"[: 2 + prng.next_int(2)])
    start = random_towers(prng, blocks)
    target = random_towers(prng, blocks)
    facts = []
    for tower in target:
        facts.append(f"ontable({tower[0]})")
        for below, above in zip(tower, tower[1:]):
            facts.append(f"on({above},{below})")
        facts.append(f"clear({tower[-1]})")
    prng.shuffle(facts)
    return {"blocks": blocks, "start": start, "goal": facts[: 1 + prng.next_int(3)]}


@generator("systems/dining-philosophers")
def dinner(prng: Prng) -> dict:
    """Two to six philosophers, any strategy, one to three meals each."""
    n = 2 + prng.next_int(5)
    nodes = []
    for i in range(n):
        a = math.radians(90 - 360 * i / n)
        nodes.append({"label": f"P{i}", "x": round(0.5 + 0.4 * math.cos(a), 3), "y": round(0.5 - 0.4 * math.sin(a), 3)})
    for j in range(n):
        a = math.radians(90 - 360 * j / n + 180 / n)
        nodes.append({"label": f"F{j}", "x": round(0.5 + 0.3 * math.cos(a), 3), "y": round(0.5 - 0.3 * math.sin(a), 3)})
    edges = []
    for i in range(n):
        edges.append([i, n + i])
        edges.append([i, n + (i + 1) % n])
    return {
        "strategy": ["naive", "ordered", "waiter"][prng.next_int(3)],
        "meals": 1 + prng.next_int(3),
        "seed": prng.next_int(1_000_000),
        "table": {"directed": False, "nodes": nodes, "edges": edges},
    }


@generator("systems/peterson-algorithm")
def two_threads(prng: Prng) -> dict:
    """Any variant, one to three rounds, a scripted prefix of up to 12 steps, then random steps."""
    return {
        "variant": ["peterson", "turn-first", "flags-only"][prng.next_int(3)],
        "rounds": 1 + prng.next_int(3),
        "schedule": "".join(str(prng.next_int(2)) for _ in range(prng.next_int(13))),
        "seed": prng.next_int(1_000_000),
    }


@generator("systems/readers-writers")
def lock_script(prng: Prng) -> dict:
    """Two to six readers and writers arriving over the first ten ticks, each holding the lock one to four ticks."""
    threads = []
    readers = writers = 0
    for _ in range(2 + prng.next_int(5)):
        if prng.next_int(2) == 0:
            readers += 1
            threads.append([f"R{readers}", "read", prng.next_int(11), 1 + prng.next_int(4)])
        else:
            writers += 1
            threads.append([f"W{writers}", "write", prng.next_int(11), 1 + prng.next_int(4)])
    return {"policy": ["readers", "writers"][prng.next_int(2)], "ticks": 8 + prng.next_int(13), "threads": threads}


@generator("systems/page-table-translation")
def address_stream(prng: Prng) -> dict:
    """Small address splits, four to sixteen frames, a TLB of one to four entries and up to 15 accesses,
    some of them to the same page. Memory may run out."""
    dir_bits, table_bits, offset_bits = 1 + prng.next_int(2), 1 + prng.next_int(3), 2 + prng.next_int(4)
    pages = 1 << (dir_bits + table_bits)
    favourites = [prng.next_int(pages) for _ in range(3)]
    accesses = []
    for _ in range(1 + prng.next_int(15)):
        page = favourites[prng.next_int(3)] if prng.next_int(2) == 0 else prng.next_int(pages)
        accesses.append((page << offset_bits) + prng.next_int(1 << offset_bits))
    return {
        "dir_bits": dir_bits,
        "table_bits": table_bits,
        "offset_bits": offset_bits,
        "frames": 4 + prng.next_int(13),
        "tlb": 1 + prng.next_int(4),
        "accesses": accesses,
    }


@generator("systems/slab-allocator")
def slab_requests(prng: Prng) -> dict:
    """One to three caches of 16, 32 or 64 bytes on 128-byte pages, two to five pages, and up to 16
    allocations, frees (some of names that hold nothing) and reclaims. Some requests fit no cache."""
    sizes = sorted({[16, 32, 64][prng.next_int(3)] for _ in range(1 + prng.next_int(3))})
    ops: list[list] = []
    live: list[str] = []
    named = 0
    for _ in range(1 + prng.next_int(16)):
        choice = prng.next_int(10)
        if choice < 5 or not live:
            name = LETTERS[named % 26]
            named += 1
            ops.append(["alloc", name, 1 + prng.next_int(70)])
            live.append(name)
        elif choice < 9:
            name = live.pop(prng.next_int(len(live))) if prng.next_int(5) else "?"
            ops.append(["free", name])
        else:
            ops.append(["reclaim"])
    return {"sizes": sizes, "page_size": 128, "pages": 2 + prng.next_int(4), "ops": ops}
