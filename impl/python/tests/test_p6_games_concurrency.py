"""Sprague-Grundy, retrograde analysis, TD(0), STRIPS planning, dining philosophers, Peterson's
algorithm, a readers-writers lock, two-level page tables and a slab allocator, each checked against
an independent model or against the invariants that define it."""

import io
import itertools
import json
from collections import deque
from functools import lru_cache

from hypothesis import given, settings
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.p6_games_concurrency import (
    address_stream,
    blocks_problem,
    dinner,
    game_graph,
    lock_script,
    random_walk,
    slab_requests,
    subtraction_game,
    two_threads,
)
from topics.game_search import retrograde_analysis, sprague_grundy, strips_planning, td_learning
from topics.systems import dining_philosophers, page_table_translation, peterson_algorithm, readers_writers, slab_allocator


def recording() -> tuple[Tracer, io.StringIO]:
    out = io.StringIO()
    return Tracer(out), out


def events(out: io.StringIO) -> list[dict]:
    return [json.loads(line) for line in out.getvalue().splitlines()]


seeds = st.integers(0, 2**32 - 1)


# -- Sprague-Grundy ----------------------------------------------------------------------


@given(seeds)
@settings(deadline=None)
def test_grundy_numbers_decide_who_wins_the_sum(seed):
    g = subtraction_game(Prng(seed))
    moves, heaps = g["moves"], g["heaps"]

    # Model: plain game-tree search over the whole sum, heaps kept sorted.
    @lru_cache(maxsize=None)
    def mover_wins(position: tuple[int, ...]) -> bool:
        for i, size in enumerate(position):
            for s in moves:
                if s <= size:
                    after = tuple(sorted(position[:i] + (size - s,) + position[i + 1 :]))
                    if not mover_wins(after):
                        return True
        return False

    @lru_cache(maxsize=None)
    def mex(size: int) -> int:
        reached = {mex(size - s) for s in moves if s <= size}
        m = 0
        while m in reached:
            m += 1
        return m

    t, _ = recording()
    traced_heaps = t.array("heaps", heaps)
    grundy = sprague_grundy.grundy_numbers(moves, max(heaps), t)
    assert [grundy.peek(n) for n in range(max(heaps) + 1)] == [mex(n) for n in range(max(heaps) + 1)]
    heap = sprague_grundy.winning_move(moves, traced_heaps, grundy, t)
    assert (heap >= 0) == mover_wins(tuple(sorted(heaps)))
    if heap >= 0:
        after = [traced_heaps.peek(i) for i in range(len(heaps))]
        assert after[heap] < heaps[heap] and heaps[heap] - after[heap] in moves
        assert all(after[i] == heaps[i] for i in range(len(heaps)) if i != heap)
        assert not mover_wins(tuple(sorted(after)))


# -- retrograde analysis -----------------------------------------------------------------


@given(seeds)
@settings(deadline=None)
def test_retrograde_labels_match_the_fixpoint(seed):
    graph = game_graph(Prng(seed))["graph"]
    n = len(graph["nodes"])
    moves = [[v for u, v in graph["edges"] if u == w] for w in range(n)]
    # Model: relabel until nothing changes. Lost: every move reaches a won position (or there is
    # none). Won: some move reaches a lost position. Whatever is left is a draw.
    label = ["?"] * n
    changed = True
    while changed:
        changed = False
        for u in range(n):
            if label[u] == "?":
                if any(label[v] == "lost" for v in moves[u]):
                    label[u], changed = "won", True
                elif all(label[v] == "won" for v in moves[u]):
                    label[u], changed = "lost", True
    t, _ = recording()
    outcome = retrograde_analysis.solve(t.graph("game", graph), t)
    names = {retrograde_analysis.UNKNOWN: "?", retrograde_analysis.WON: "won", retrograde_analysis.LOST: "lost"}
    assert [names[o] for o in outcome] == label


# -- TD(0) -------------------------------------------------------------------------------


@given(seeds)
@settings(deadline=None)
def test_td_estimates_match_a_direct_replay_and_the_screen_shows_them(seed):
    w = random_walk(Prng(seed))
    n = len(w["chain"]["nodes"]) - 2
    # Model: the same walks, drawn from the same generator, with the TD(0) update written out.
    prng = Prng(w["seed"])
    expected = [[0.0] + [0.5] * n + [0.0] for _ in w["rates"]]
    for _ in range(w["episodes"]):
        s = (n + 1) // 2
        while 0 < s <= n:
            after = s - 1 if prng.next_int(2) == 0 else s + 1
            reward = 1.0 if after == n + 1 else 0.0
            for v, rate in zip(expected, w["rates"]):
                v[s] += rate * (reward + v[after] - v[s])
            s = after
    t, out = recording()
    walk = td_learning.RandomWalk(t.graph("chain", w["chain"]), w["rates"], Prng(w["seed"]), t)
    walk.learn(w["episodes"], w["shown"], w["every"])
    for got, want in zip(walk.value, expected):
        assert all(abs(a - b) < 1e-12 for a, b in zip(got, want))
    # Episodes run while recording is paused, but the table must end up showing the final estimates.
    shown = {}
    for e in events(out):
        if e["op"] == "grid.set" and e["id"] == "values":
            shown[(e["r"], e["c"])] = e["value"]
    for k in range(len(w["rates"])):
        for s in range(1, n + 1):
            assert shown[(s - 1, k + 1)] == walk.value[k][s]
            assert abs(shown[(s - 1, 0)] - s / (n + 1)) < 1e-12


# -- STRIPS planning ---------------------------------------------------------------------


def facts_of(towers: frozenset, held: str | None) -> set[str]:
    facts = set()
    for tower in towers:
        facts.add(f"ontable({tower[0]})")
        facts.update(f"on({above},{below})" for below, above in zip(tower, tower[1:]))
        facts.add(f"clear({tower[-1]})")
    facts.add(f"holding({held})" if held else "handempty")
    return facts


def successors(towers: frozenset, held: str | None):
    """Every (action name, towers, held) one move away, worked out on the towers themselves."""
    if held is None:
        for tower in towers:
            rest = towers - {tower}
            if len(tower) == 1:
                yield f"pickup({tower[0]})", rest, tower[0]
            else:
                yield f"unstack({tower[-1]},{tower[-2]})", rest | {tower[:-1]}, tower[-1]
    else:
        yield f"putdown({held})", towers | {(held,)}, None
        for tower in towers:
            yield f"stack({held},{tower[-1]})", (towers - {tower}) | {tower + (held,)}, None


@given(seeds)
@settings(deadline=None)
def test_strips_plan_is_valid_and_as_short_as_a_search_over_towers(seed):
    p = blocks_problem(Prng(seed))
    goal = set(p["goal"])
    start = (frozenset(tuple(tower) for tower in p["start"]), None)
    # Model: breadth-first search over arrangements of towers.
    distance = {start: 0}
    queue = deque([start])
    shortest = None
    while queue:
        state = queue.popleft()
        if goal <= facts_of(*state):
            shortest = distance[state]
            break
        for _, towers, held in successors(*state):
            if (towers, held) not in distance:
                distance[(towers, held)] = distance[state] + 1
                queue.append((towers, held))
    t, _ = recording()
    world = strips_planning.BlocksWorld(p["blocks"])
    plan = strips_planning.Planner(world, t).search(
        world.from_towers(p["start"]), strips_planning.mask([world.fact(f) for f in p["goal"]])
    )
    assert shortest is not None and plan is not None and len(plan) == shortest
    state = start
    for action in plan:
        options = {name: (towers, held) for name, towers, held in successors(*state)}
        assert action.name in options
        state = options[action.name]
    assert goal <= facts_of(*state)


# -- dining philosophers -----------------------------------------------------------------


@given(seeds)
@settings(deadline=None)
def test_dining_forks_are_never_shared_and_only_the_naive_table_deadlocks(seed):
    d = dinner(Prng(seed))
    t, out = recording()
    table = dining_philosophers.Table(t.graph("table", d["table"]), d["strategy"], d["meals"], d["seed"], t)
    table.dine()
    n = table.n
    # Replay the trace: an edge marked "path" is a fork in a philosopher's hand.
    holding: set[tuple[int, int]] = set()
    seated = 0
    for e in events(out):
        if e["op"] == "graph.edge":
            edge = (e["u"], e["v"])
            if e["state"] == "path":
                assert not any(fork == e["v"] for _, fork in holding), "a fork is in two hands"
                holding.add(edge)
            else:
                holding.discard(edge)
        elif e["op"] == "graph.node" and e["state"] == "done":
            i = e["node"]
            assert (i, n + i) in holding and (i, n + (i + 1) % n) in holding, "eating without both forks"
        elif e["op"] == "var" and e["name"] == "seated":
            seated = e["value"]
            assert seated <= n - 1
    finished = all(eaten == d["meals"] for eaten in table.eaten)
    if d["strategy"] != "naive":
        assert finished
    elif not finished:
        # A deadlock: everyone left holds their first fork and waits for the second.
        assert all(table.at[i] == dining_philosophers.HAS_FIRST for i in range(n))


# -- Peterson's algorithm ----------------------------------------------------------------


def peterson_model(variant: str, rounds: int, schedule: str, seed: int) -> tuple[int, list[int]]:
    """An interpreter for the three programs, written over the lines of code. Returns the most
    threads ever in the critical section at once and the rounds each thread finished."""
    program = {
        "peterson": ["raise", "turn", "flag?", "turn?", "cs", "lower"],
        "turn-first": ["turn", "raise", "flag?", "turn?", "cs", "lower"],
        "flags-only": ["raise", "flag?", "cs", "lower"],
    }[variant]
    flag, turn, line, done = [0, 0], 0, [0, 0], [0, 0]
    inside = most = 0
    prng = Prng(seed)
    for now in range(1, peterson_algorithm.MAX_STEPS + 1):
        if done == [rounds, rounds]:
            break
        spinning = [done[i] == rounds or (program[line[i]] == "flag?" and "turn?" not in program and flag[1 - i]) for i in range(2)]
        if all(spinning):
            break
        i = int(schedule[now - 1]) if now <= len(schedule) else prng.next_int(2)
        if done[i] == rounds:
            i = 1 - i
        op = program[line[i]]
        if op == "raise":
            flag[i], line[i] = 1, line[i] + 1
        elif op == "turn":
            turn, line[i] = 1 - i, line[i] + 1
        elif op == "flag?":
            if not flag[1 - i]:
                line[i] = program.index("cs")
            elif "turn?" in program:
                line[i] = program.index("turn?")
        elif op == "turn?":
            line[i] = program.index("flag?") if turn == 1 - i else program.index("cs")
        elif op == "cs":
            line[i] = program.index("lower")
        else:
            flag[i] = 0
            done[i] += 1
            line[i] = 0
        if op in ("flag?", "turn?") and program[line[i]] == "cs":
            inside += 1
            most = max(most, inside)
        elif op == "cs":
            inside -= 1
    return most, done


@given(seeds)
@settings(deadline=None)
def test_peterson_matches_an_interpreter_and_keeps_mutual_exclusion(seed):
    p = two_threads(Prng(seed))
    t, _ = recording()
    peterson = peterson_algorithm.Peterson(p["variant"], p["rounds"], t)
    most = peterson.simulate(p["schedule"], p["seed"])
    assert (most, peterson.done) == peterson_model(p["variant"], p["rounds"], p["schedule"], p["seed"])
    if p["variant"] != "turn-first":
        assert most <= 1
    if p["variant"] == "peterson":
        assert peterson.done == [p["rounds"], p["rounds"]]


def test_every_short_schedule_keeps_peterson_safe_and_some_break_turn_first():
    worst = {}
    for variant in ("peterson", "turn-first"):
        worst[variant] = 0
        for bits in itertools.product("01", repeat=10):
            t, _ = recording()
            peterson = peterson_algorithm.Peterson(variant, 1, t)
            worst[variant] = max(worst[variant], peterson.simulate("".join(bits), 0))
    assert worst == {"peterson": 1, "turn-first": 2}


# -- readers-writers lock ----------------------------------------------------------------


@given(seeds)
@settings(deadline=None)
def test_readers_writers_exclusion_and_policies(seed):
    s = lock_script(Prng(seed))
    threads, ticks = s["threads"], s["ticks"]
    t, out = recording()
    got = readers_writers.Lock(s["policy"], threads, ticks, t).simulate()
    columns: dict[int, list[tuple[int, str]]] = {}
    for e in events(out):
        if e["op"] == "grid.mark" and e["id"] == "timeline" and e["state"] in ("done", "target"):
            columns.setdefault(e["c"], []).append((e["r"], e["state"]))
    for marks in columns.values():
        if any(state == "target" for _, state in marks):
            assert len(marks) == 1, "a writer shares the lock"
    writes = [thread[1] == "write" for thread in threads]
    for i, (_, _, arrive, hold) in enumerate(threads):
        if got[i] >= 0:
            assert got[i] >= arrive
            held = sorted(c for c, marks in columns.items() if any(r == i for r, _ in marks))
            assert held == list(range(got[i], min(got[i] + hold, ticks)))
    writing = {c for c, marks in columns.items() if any(state == "target" for _, state in marks)}
    for i, (_, _, arrive, _) in enumerate(threads):
        if writes[i]:
            continue
        if s["policy"] == "readers":
            # A reader goes in at the first tick from its arrival when nobody is writing.
            free = [c for c in range(arrive, ticks) if c not in writing]
            assert got[i] == (free[0] if free else -1) or (got[i] == -1 and arrive >= ticks)
        elif got[i] >= 0:
            # No reader passes a writer that is waiting.
            for w in range(len(threads)):
                if writes[w] and threads[w][2] <= got[i]:
                    assert 0 <= got[w] < got[i]
    # Writers get the lock in the order they arrived.
    order = sorted((threads[w][2], w) for w in range(len(threads)) if writes[w])
    granted = [got[w] for _, w in order]
    served = [g for g in granted if g >= 0]
    assert served == sorted(served) and granted[: len(served)] == served


# -- page tables and the TLB -------------------------------------------------------------


@given(seeds)
@settings(deadline=None)
def test_translation_matches_a_dictionary_model(seed):
    a = address_stream(Prng(seed))
    # Model: dictionaries for the two levels, frames handed out in order, an LRU dictionary for the TLB.
    next_frame, tables, pages, tlb = 1, {}, {}, {}
    hits = misses = faults = 0
    expected = []
    for now, address in enumerate(a["accesses"], start=1):
        page = address >> a["offset_bits"]
        if page in tlb:
            hits += 1
        else:
            misses += 1
            directory = page >> a["table_bits"]
            if directory not in tables:
                faults += 1
                if next_frame == a["frames"]:
                    expected.append(-1)
                    break
                tables[directory] = next_frame
                next_frame += 1
            if page not in pages:
                faults += 1
                if next_frame == a["frames"]:
                    expected.append(-1)
                    break
                pages[page] = next_frame
                next_frame += 1
            if len(tlb) == a["tlb"]:
                del tlb[min(tlb, key=tlb.get)]
        tlb[page] = now
        expected.append(pages[page] * (1 << a["offset_bits"]) + address % (1 << a["offset_bits"]))
    t, _ = recording()
    mmu = page_table_translation.Mmu(a["dir_bits"], a["table_bits"], a["offset_bits"], a["frames"], a["tlb"], t)
    results = []
    for now, address in enumerate(a["accesses"], start=1):
        results.append(mmu.translate(address, now))
        if results[-1] < 0:
            break
    assert results == expected
    assert (mmu.hits, mmu.misses, mmu.faults) == (hits, misses, faults)


# -- slab allocator ----------------------------------------------------------------------


@given(seeds)
@settings(deadline=None)
def test_slab_lists_match_occupancy_and_pages_are_taken_only_when_needed(seed):
    r = slab_requests(Prng(seed))
    t, _ = recording()
    a = slab_allocator.SlabAllocator(r["sizes"], r["page_size"], r["pages"], t)

    def slabs(cache):
        return [slab for kind in range(3) for slab in a.lists[cache][kind]]

    def free_slots(cache):
        return sum(slab.objects.count(None) for slab in slabs(cache))

    live: set[str] = set()
    for op in r["ops"]:
        owned = sum(1 for o in a.owner if o >= 0)
        if op[0] == "alloc":
            fits = [c for c, size in enumerate(r["sizes"]) if size >= op[2]]
            had_partial = fits and bool(a.lists[fits[0]][slab_allocator.PARTIAL])
            partial_before = list(a.lists[fits[0]][slab_allocator.PARTIAL]) if fits else []
            can = bool(fits) and (free_slots(fits[0]) > 0 or owned < r["pages"])
            needs_page = bool(fits) and free_slots(fits[0]) == 0
            assert a.alloc(op[1], op[2]) == can
            if can:
                live.add(op[1])
                slab, _, _ = a.where[op[1]]
                if had_partial:
                    assert slab is partial_before[0]
                assert sum(1 for o in a.owner if o >= 0) == owned + (1 if needs_page else 0)
        elif op[0] == "free":
            a.free(op[1])
            live.discard(op[1])
        else:
            empty = sum(len(a.lists[c][slab_allocator.EMPTY]) for c in range(len(r["sizes"])))
            assert a.reclaim() == empty
            assert sum(1 for o in a.owner if o >= 0) == owned - empty
        # Every slab sits on the list its occupancy says, and objects never share a slot.
        for c in range(len(r["sizes"])):
            for kind, slabs_on_list in enumerate(a.lists[c]):
                for slab in slabs_on_list:
                    used = len(slab.objects) - slab.objects.count(None)
                    want = slab_allocator.EMPTY if used == 0 else slab_allocator.FULL if None not in slab.objects else slab_allocator.PARTIAL
                    assert kind == want
                    assert a.owner[slab.page] == c
        assert set(a.where) == live
        assert len({(slab.page, slot) for slab, slot, _ in a.where.values()}) == len(live)
