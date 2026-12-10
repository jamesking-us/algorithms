from algoviz import Prng

from . import generator

LETTERS = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"


@generator("systems/write-ahead-log")
def wal_operations(prng: Prng) -> dict:
    """Two to four pages and one to three transactions doing up to 12 operations. A transaction holds
    every page it updates until it commits, so no two uncommitted transactions share a page. The buffer
    manager writes pages at random, dirty or clean, committed or not."""
    pages = 2 + prng.next_int(3)
    transactions = 1 + prng.next_int(3)
    values = [10 * (1 + prng.next_int(30)) for _ in range(pages)]
    owner = [0] * (pages + 1)  # the uncommitted transaction holding each page, 0 for none
    done = [False] * (transactions + 1)
    ops: list[list] = []
    records = 0
    updates = 0
    for _ in range(1 + prng.next_int(12)):
        choice = prng.next_int(5)
        txn = 1 + prng.next_int(transactions)
        page = 1 + prng.next_int(pages)
        if choice <= 2 and not done[txn] and owner[page] in (0, txn):
            owner[page] = txn
            ops.append(["update", txn, page, 10 * (1 + prng.next_int(30))])
            records += 1
            updates += 1
        elif choice == 3 and not done[txn] and txn in owner:
            done[txn] = True
            for p in range(pages + 1):
                if owner[p] == txn:
                    owner[p] = 0
            ops.append(["commit", txn])
            records += 1
        else:
            ops.append(["write", page])
    # Room for every record of normal processing, and for a compensation record per update after them.
    return {"values": values, "transactions": transactions, "log_size": max(1, records + updates), "ops": ops}


@generator("systems/mvcc")
def mvcc_schedule(prng: Prng) -> dict:
    """One to three keys and two to four transactions that begin, read, write and commit in a random
    interleaving, with a vacuum now and then. There are enough slots for every version ever written."""
    keys = 1 + prng.next_int(3)
    transactions = 2 + prng.next_int(3)
    initial = [10 * (1 + prng.next_int(20)) for _ in range(keys)]
    state = [0] * (transactions + 1)  # 0 not begun, 1 running, 2 finished
    schedule: list[list] = []
    writes = 0
    for _ in range(4 + prng.next_int(20)):
        txn = 1 + prng.next_int(transactions)
        choice = prng.next_int(10)
        if choice == 0:
            schedule.append(["vacuum"])
        elif state[txn] == 0:
            state[txn] = 1
            schedule.append(["begin", txn])
        elif state[txn] == 2:
            continue
        elif choice <= 4:
            schedule.append(["read", txn, 1 + prng.next_int(keys)])
        elif choice <= 7:
            schedule.append(["write", txn, 1 + prng.next_int(keys), 10 * (1 + prng.next_int(20))])
            writes += 1
        else:
            state[txn] = 2
            schedule.append(["commit", txn])
    return {"initial": initial, "slots": keys + writes, "transactions": transactions, "schedule": schedule}


def complete_graph(n: int, prefix: str) -> dict:
    return {"directed": False, "nodes": [{"label": f"{prefix}{i + 1}"} for i in range(n)],
            "edges": [[u, v] for u in range(n) for v in range(u + 1, n)]}


@generator("systems/bully-election")
def bully_run(prng: Prng) -> dict:
    """Three to seven processes, the highest crashing first, others crashing or coming back later, and
    one to three processes noticing. Timeouts cover a round trip, so the election is always correct."""
    n = 3 + prng.next_int(5)
    delay = 1 + prng.next_int(3)
    crashes = [[n - 1, 1, -1 if prng.next_int(2) == 0 else 2 + prng.next_int(20)]]
    others = list(range(n - 1))
    for _ in range(prng.next_int(3)):
        process = others.pop(prng.next_int(len(others)))
        down = 1 + prng.next_int(20)
        crashes.append([process, down, -1 if prng.next_int(2) == 0 else down + 1 + prng.next_int(10)])
    detections = [[prng.next_int(n - 1), 2 + prng.next_int(10)] for _ in range(1 + prng.next_int(3))]
    return {"graph": complete_graph(n, "P"), "seed": prng.next_int(1000), "delay": delay,
            "timeout": 2 * delay + prng.next_int(3), "ticks": 80, "crashes": crashes, "detections": detections}


@generator("systems/chandy-lamport-snapshot")
def token_passing(prng: Prng) -> dict:
    """Two to four processes on a complete or a ring network, passing tokens at random, with one or two
    of them starting a snapshot somewhere in the run. The generator follows the markers too, so that it
    knows what each receive delivers and never sends tokens a process does not have."""
    n = 2 + prng.next_int(3)
    if prng.next_int(2) == 0:
        edges = [[p, (p + 1) % n] for p in range(n)]
    else:
        edges = [[u, v] for u in range(n) for v in range(n) if u != v]
    tokens = [prng.next_int(10) for _ in range(n)]
    balance = list(tokens)
    queues: list[list[int]] = [[] for _ in edges]  # what is in each channel: tokens, or -1 for a marker
    recorded = [False] * n

    def record(p: int) -> None:
        recorded[p] = True
        for c, (u, _) in enumerate(edges):
            if u == p:
                queues[c].append(-1)

    events: list[list] = []
    length = 3 + prng.next_int(20)
    starts = sorted(prng.next_int(length) for _ in range(1 + prng.next_int(2)))
    for k in range(length):
        for s in starts:
            if s == k:
                p = prng.next_int(n)
                events.append(["snapshot", p])
                if not recorded[p]:
                    record(p)
        busy = [c for c in range(len(edges)) if queues[c]]
        if busy and prng.next_int(2) == 0:
            c = busy[prng.next_int(len(busy))]
            u, v = edges[c]
            message = queues[c].pop(0)
            if message >= 0:
                balance[v] += message
            elif not recorded[v]:
                record(v)
            events.append(["receive", u, v])
            continue
        u, v = edges[prng.next_int(len(edges))]
        if balance[u] > 0:
            amount = 1 + prng.next_int(balance[u])
            balance[u] -= amount
            queues[edges.index([u, v])].append(amount)
            events.append(["send", u, v, amount])
    graph = {"directed": True, "nodes": [{"label": LETTERS[p]} for p in range(n)], "edges": edges}
    return {"graph": graph, "tokens": tokens, "events": events}


@generator("systems/paxos")
def paxos_run(prng: Prng) -> dict:
    """Two proposers and three or five acceptors, with random start times, link delays, back-off times and
    up to a minority of crashed acceptors."""
    acceptors = 3 if prng.next_int(2) == 0 else 5
    nodes = [{"label": "P1"}, {"label": "P2"}] + [{"label": f"A{a + 1}"} for a in range(acceptors)]
    edges = [[p, 2 + a] for p in range(2) for a in range(acceptors)]
    down = []
    for a in range(acceptors):
        if len(down) < acceptors // 2 and prng.next_int(4) == 0:
            down.append(a)
    starts = [1 + prng.next_int(8), -1 if prng.next_int(4) == 0 else 1 + prng.next_int(8)]
    return {"graph": {"directed": False, "nodes": nodes, "edges": edges},
            "values": [10 * (1 + prng.next_int(9)), 10 * (1 + prng.next_int(9))], "starts": starts,
            "delays": [[1 + prng.next_int(4) for _ in range(acceptors)] for _ in range(2)],
            "retry": [1 + prng.next_int(6), 1 + prng.next_int(6)], "down": down, "ticks": 10 + prng.next_int(50)}
