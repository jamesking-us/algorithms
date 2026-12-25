"""Generators for the hardware and runtime topics of phase 10: a CPU cache, array and list layouts in
memory, MESI coherence, Tomasulo's algorithm, spinlocks and read-copy-update, generational collection,
a PID controller and the power of two choices."""

from algoviz import Prng

from . import generator


@generator("systems/cache-simulator")
def cache_accesses(prng: Prng) -> dict:
    """A cache of 2, 4 or 8 lines of 1, 2 or 4 words, read by 4 to 40 addresses below 64: runs of
    sequential addresses, strided runs and random ones, mixed."""
    lines = [2, 4, 8][prng.next_int(3)]
    block = [1, 2, 4][prng.next_int(3)]
    ways = 1
    for _ in range(prng.next_int(4)):
        if ways < lines:
            ways *= 2
    addresses: list[int] = []
    count = 4 + prng.next_int(37)
    while len(addresses) < count:
        start = prng.next_int(64)
        stride = [1, block, lines * block, 1 + prng.next_int(9)][prng.next_int(4)]
        for k in range(1 + prng.next_int(8)):
            if len(addresses) < count:
                addresses.append((start + k * stride) % 64)
    return {"block": block, "lines": lines, "ways": ways, "addresses": addresses}


@generator("systems/memory-locality")
def memory_layout(prng: Prng) -> dict:
    """1 to 12 values, lines of 1, 2, 4 or 8 words, a cache of 1 to 4 lines, and nodes of 2 to 5 words that do
    not overlap, in order or shuffled over up to 20 spare places, whether or not they start a line."""
    size = 1 + prng.next_int(12)
    node_words = 2 + prng.next_int(4)
    places = list(range(size + prng.next_int(21)))
    if prng.next_int(3) > 0:
        for i in range(len(places) - 1, 0, -1):
            j = prng.next_int(i + 1)
            places[i], places[j] = places[j], places[i]
    start = size + prng.next_int(8)
    return {
        "values": [prng.next_int(100) for _ in range(size)],
        "line": [1, 2, 4, 8][prng.next_int(4)],
        "lines": 1 + prng.next_int(4),
        "node_words": node_words,
        "nodes": [start + place * node_words for place in places[:size]],
    }


@generator("systems/mesi-coherence")
def coherence_program(prng: Prng) -> dict:
    """Two or three cores with one or two lines of cache over one to three memory lines of one or two
    words, and up to 16 reads and writes."""
    cores = 2 + prng.next_int(2)
    words = 1 + prng.next_int(2)
    lines = 1 + prng.next_int(3)
    ops = []
    for _ in range(1 + prng.next_int(16)):
        core = prng.next_int(cores)
        address = prng.next_int(lines * words)
        if prng.next_int(2) == 0:
            ops.append([core, "read", address])
        else:
            ops.append([core, "write", address, 1 + prng.next_int(99)])
    return {"cores": cores, "slots": 1 + prng.next_int(2), "lines": lines, "words": words, "ops": ops}


def sequential_values(registers: list[int], program: list[list[str]]) -> list[int]:
    """Every result the program computes when run one instruction at a time."""
    values = list(registers)
    results = []
    for op, dest, left, right in program:
        a, b = values[int(left[1:])], values[int(right[1:])]
        if op == "ADD":
            result = a + b
        elif op == "SUB":
            result = a - b
        elif op == "MUL":
            result = a * b
        elif b == 0:
            result = 0
        else:
            result = abs(a) // abs(b) * (-1 if (a < 0) != (b < 0) else 1)
        values[int(dest[1:])] = result
        results.append(result)
    return results


@generator("systems/tomasulo")
def tomasulo_program(prng: Prng) -> dict:
    """One to seven instructions over eight registers holding 1 to 9, with one to three add stations and
    one or two multiply stations. A program whose values grow past a million is drawn again."""
    while True:
        registers = [1 + prng.next_int(9) for _ in range(8)]
        program = []
        for _ in range(1 + prng.next_int(7)):
            op = ["ADD", "SUB", "MUL", "DIV"][prng.next_int(4)]
            program.append([op] + [f"F{prng.next_int(8)}" for _ in range(3)])
        if all(abs(value) < 1_000_000 for value in sequential_values(registers, program)):
            return {"registers": registers, "adders": 1 + prng.next_int(3), "multipliers": 1 + prng.next_int(2),
                    "program": program}


@generator("systems/spinlocks-and-rcu")
def lock_schedule(prng: Prng) -> dict:
    """A test-and-set, ticket or MCS lock, or read-copy-update with or without a grace period, for two or
    three threads taking their turn up to three times, with a random schedule of up to 30 steps."""
    mechanism = ["tas", "ticket", "mcs", "rcu"][prng.next_int(4)]
    threads = 2 + prng.next_int(2)
    schedule = "".join(str(prng.next_int(threads)) for _ in range(prng.next_int(31)))
    script = {"mechanism": mechanism, "threads": threads, "rounds": 1 + prng.next_int(3),
              "critical": 1 + prng.next_int(3), "schedule": schedule}
    if mechanism == "rcu":
        script["grace"] = prng.next_int(2) == 0
    return script


@generator("systems/generational-gc")
def heap_program(prng: Prng) -> dict:
    """A nursery of two to five slots, with or without the write barrier, and up to 24 operations:
    allocations, roots added and dropped, pointers stored and cleared, and collections."""
    names: list[str] = []
    ops: list[list[str]] = []
    for _ in range(1 + prng.next_int(24)):
        kind = prng.next_int(10)
        if kind < 3 or not names:
            name = chr(ord("A") + len(names)) if len(names) < 26 else None
            if name is None:
                continue
            names.append(name)
            ops.append(["new", name])
        elif kind < 5:
            ops.append(["root" if prng.next_int(3) > 0 else "drop", names[prng.next_int(len(names))]])
        elif kind < 8:
            source = names[prng.next_int(len(names))]
            target = names[prng.next_int(len(names))]
            ops.append(["link" if prng.next_int(3) > 0 else "unlink", source, target])
        else:
            ops.append(["minor"])
    return {"nursery": 2 + prng.next_int(4), "barrier": prng.next_int(3) > 0, "ops": ops}


@generator("systems/pid-controller")
def controller_gains(prng: Prng) -> dict:
    """Gains in tenths, a target of 5 to 30, 10 to 50 ticks, and sometimes a limit on the heater and a
    window left open for a while."""
    ticks = 10 + prng.next_int(41)
    script = {"kp": prng.next_int(61) / 10, "ki": prng.next_int(6) / 10, "kd": prng.next_int(61) / 10,
              "target": 5 + prng.next_int(26), "ticks": ticks}
    if prng.next_int(2) == 0:
        script["cap"] = 10 + prng.next_int(51)
    if prng.next_int(2) == 0:
        start = prng.next_int(ticks)
        script["cold"] = [start, start + 1 + prng.next_int(ticks), -(1 + prng.next_int(30))]
    return script


@generator("systems/power-of-two-choices")
def balls_and_bins(prng: Prng) -> dict:
    """Up to 50 balls into 2 to 12 bins, with loads refreshed every 1 to 12 balls."""
    return {"bins": 2 + prng.next_int(11), "balls": 1 + prng.next_int(50), "stale": 1 + prng.next_int(12),
            "seed": prng.next_int(1_000_000)}
