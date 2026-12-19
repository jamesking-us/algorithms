from algoviz import Prng

from . import generator

# Short keys for the hash array mapped trie. With an 8-bit hash and this many keys, some pairs share
# their first slots, and "emu" and "wasp" share the whole hash.
HAMT_KEYS = [
    "ant", "bat", "bee", "boa", "cat", "cod", "cow", "dog", "eel", "elk", "emu", "fox", "gnu", "hen", "jay",
    "koi", "owl", "pig", "ram", "rat", "wasp", "yak", "asp", "ape", "auk", "bug", "cub", "doe", "ewe", "fly",
]  # fmt: skip
PRIMES = [7, 11, 13, 17, 19, 23]


@generator("hashing/hash-array-mapped-trie")
def hamt_operations(prng: Prng) -> dict:
    """Four to twelve inserts, lookups and saved versions over a pool of thirty keys, a third of it in use."""
    pool = list(HAMT_KEYS)
    prng.shuffle(pool)
    pool = pool[: 4 + prng.next_int(7)]
    if prng.next_int(3) == 0:
        pool += ["emu", "wasp"]  # a full collision
    operations = []
    saved = 0
    for _ in range(4 + prng.next_int(9)):
        roll = prng.next_int(10)
        key = pool[prng.next_int(len(pool))]
        if roll < 6:
            operations.append(["insert", key, 1 + prng.next_int(99)])
        elif roll < 7 and saved < 3:
            operations.append(["save"])
            saved += 1
        elif saved > 0 and prng.next_int(2) == 0:
            operations.append(["get", key, 1 + prng.next_int(saved)])
        else:
            operations.append(["get", key])
    return {"operations": operations}


@generator("searching/learned-index")
def learned_index_script(prng: Prng) -> dict:
    """Two to twenty sorted keys, sometimes clustered or with one far-off key, one or two stages, and a few
    lookups, inserts, widenings and refits."""
    count = 2 + prng.next_int(19)
    shape = prng.next_int(3)
    chosen: set[int] = set()
    while len(chosen) < count:
        if shape == 1:  # clusters
            chosen.add(200 * prng.next_int(5) + prng.next_int(12))
        else:
            chosen.add(prng.next_int(1000))
    keys = sorted(chosen)
    if shape == 2:
        keys.append(20000 + prng.next_int(80000))  # one far-off key
    stages = 1 + prng.next_int(2)
    operations: list[list] = []
    present = set(keys)
    inserts = 0
    for _ in range(2 + prng.next_int(5)):
        roll = prng.next_int(8)
        if roll < 4:
            stored = sorted(present)
            key = stored[prng.next_int(len(stored))] if prng.next_int(3) > 0 else prng.next_int(1100)
            operations.append(["lookup", key])
        elif roll < 6 and inserts < 3:
            key = prng.next_int(1100)
            if key not in present:
                present.add(key)
                inserts += 1
                operations.append(["insert", key])
        elif roll < 7:
            operations.append(["widen"])
        else:
            operations.append(["retrain"])
    top = max(present)
    plane = {"x_min": -top // 20 - 1, "x_max": top + top // 20 + 1, "y_min": -2, "y_max": len(present) + 2,
             "x_label": "key", "y_label": "slot"}  # fmt: skip
    return {"keys": keys, "stages": stages, "leaves": 2 + prng.next_int(3), "plane": plane, "operations": operations}


@generator("mathematics/hamming-code")
def hamming_word(prng: Prng) -> dict:
    """Four data bits, with or without the eighth bit, and no, one, two or three flipped positions."""
    extended = prng.next_int(2) == 1
    positions = list(range(1, 9 if extended else 8))
    prng.shuffle(positions)
    data = [prng.next_int(2) for _ in range(4)]
    return {"data": data, "flips": positions[: prng.next_int(4)], "extended": extended}


def polynomial_values(prime: int, data: list[int], n: int) -> list[int]:
    """The values at x = 0..n-1 of the polynomial of degree below len(data) with the data as its values at
    x = 0..len(data)-1, modulo the prime. Found by solving for the coefficients, not by Lagrange's formula."""
    k = len(data)
    rows = [[pow(x, j, prime) for j in range(k)] + [data[x]] for x in range(k)]
    for col in range(k):
        pivot = next(r for r in range(col, k) if rows[r][col] != 0)
        rows[col], rows[pivot] = rows[pivot], rows[col]
        scale = pow(rows[col][col], -1, prime)
        rows[col] = [v * scale % prime for v in rows[col]]
        for r in range(k):
            if r != col and rows[r][col] != 0:
                factor = rows[r][col]
                rows[r] = [(v - factor * w) % prime for v, w in zip(rows[r], rows[col])]
    coefficients = [rows[j][k] for j in range(k)]
    return [sum(c * pow(x, j, prime) for j, c in enumerate(coefficients)) % prime for x in range(n)]


@generator("mathematics/reed-solomon-code")
def reed_solomon_block(prng: Prng) -> dict:
    """Two to five data symbols modulo a prime below 24, up to four more sent, some erased (now and then too
    many), and up to two changed to a different value."""
    prime = PRIMES[prng.next_int(len(PRIMES))]
    k = 2 + prng.next_int(4)
    n = min(prime, k + prng.next_int(5))
    data = [prng.next_int(prime) for _ in range(k)]
    positions = list(range(n))
    prng.shuffle(positions)
    erased = sorted(positions[: prng.next_int(n - k + 2)])
    arrived = [x for x in positions if x not in erased]
    sent = polynomial_values(prime, data, n)
    corrupted = []
    for x in arrived[: prng.next_int(3) if prng.next_int(2) == 0 else 0]:
        corrupted.append([x, (sent[x] + 1 + prng.next_int(prime - 1)) % prime])
    return {"prime": prime, "data": data, "n": n, "erased": erased, "corrupted": corrupted}


@generator("systems/lock-free-queue")
def lock_free_script(prng: Prng) -> dict:
    """A queue or a stack holding up to three values, two or three threads with one to three operations each,
    and up to thirty scripted steps before the threads take turns."""
    queue = prng.next_int(2) == 0
    add, take = ("enq", "deq") if queue else ("push", "pop")
    value = 0
    initial = []
    for _ in range(prng.next_int(4)):
        value += 10
        initial.append(value)
    threads = []
    for _ in range(2 + prng.next_int(2)):
        ops = []
        for _ in range(1 + prng.next_int(3)):
            if prng.next_int(2) == 0:
                value += 10
                ops.append([add, value])
            else:
                ops.append([take])
        threads.append(ops)
    schedule = "".join(str(prng.next_int(len(threads))) for _ in range(prng.next_int(31)))
    return {
        "structure": "queue" if queue else "stack",
        "initial": initial,
        "threads": threads,
        "schedule": schedule,
        "versioned": prng.next_int(2) == 0,
    }


@generator("systems/branch-predictor")
def branch_program(prng: Prng) -> dict:
    """One to three branches at addresses below 16, each with a repeating pattern or a chance of being
    taken, run for up to forty branch executions."""
    branches = []
    for _ in range(1 + prng.next_int(3)):
        pc = prng.next_int(16)
        if prng.next_int(3) == 0:
            branches.append({"pc": pc, "percent": prng.next_int(101)})
        else:
            pattern = "".join("TN"[prng.next_int(2)] for _ in range(1 + prng.next_int(5)))
            branches.append({"pc": pc, "pattern": pattern})
    rounds = 1 + prng.next_int(40 // len(branches))
    return {"branches": branches, "rounds": rounds, "seed": prng.next_int(1_000_000)}


@generator("mathematics/fourier-epicycles")
def outline(prng: Prng) -> dict:
    """Three to sixteen points with whole coordinates, drawn with one or two choices of how many circles."""
    count = 3 + prng.next_int(14)
    points = [[prng.next_int(161) - 80, prng.next_int(161) - 80] for _ in range(count)]
    circles = [prng.next_int(count + 1) for _ in range(1 + prng.next_int(2))]
    steps = 8 + prng.next_int(17)
    return {
        "plane": {"x_min": -100, "x_max": 100, "y_min": -100, "y_max": 100},
        "points": points,
        "circles": circles,
        "steps": steps,
        "arm_every": 1 + prng.next_int(steps),
    }


@generator("simulation/slime-mould")
def small_dish(prng: Prng) -> dict:
    """A dish of 8 to 16 cells a side with 5 to 40 agents, up to two food cells, and up to 20 steps."""
    size = 8 + prng.next_int(9)
    steps = 4 + prng.next_int(17)
    food = [[prng.next_int(size), prng.next_int(size)] for _ in range(prng.next_int(3))]
    return {
        "size": size,
        "agents": 5 + prng.next_int(36),
        "reach": [1.0, 2.0, 3.0][prng.next_int(3)],
        "spread": 1 + prng.next_int(3),
        "turn": 1 + prng.next_int(3),
        "deposit": [1.0, 5.0][prng.next_int(2)],
        "decay": [0.5, 0.7, 0.9][prng.next_int(3)],
        "sensing": prng.next_int(4) > 0,
        "food": food,
        "food_amount": [10.0, 30.0][prng.next_int(2)] if food else 0.0,
        "steps": steps,
        "show_every": 1 + prng.next_int(steps),
        "bright": 12.0,
        "seed": prng.next_int(1_000_000),
    }


@generator("geometry/ray-tracing-bvh")
def circle_scene(prng: Prng) -> dict:
    """One to fourteen circles, which may overlap, seen from an eye at the left through two to ten rays; either
    split rule, and sometimes one ray followed."""
    circles = []
    for _ in range(1 + prng.next_int(14)):
        x = 10 + prng.next_int(113) / 4.0
        y = 2 + prng.next_int(105) / 4.0
        circles.append([x, y, (1 + prng.next_int(6)) / 2.0])
    rays = 2 + prng.next_int(9)
    top = 2 + prng.next_int(12)
    return {
        "plane": {"x_min": 0, "x_max": 40, "y_min": 0, "y_max": 30},
        "circles": circles,
        "eye": [1 + prng.next_int(5), 5 + prng.next_int(21)],
        "screen": [[8, top], [8, top + 2 + prng.next_int(14)]],
        "rays": rays,
        "split": ["median", "midpoint"][prng.next_int(2)],
        "follow": prng.next_int(rays + 1) - 1,
    }
