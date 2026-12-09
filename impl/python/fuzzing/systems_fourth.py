from algoviz import Prng
from algoviz.generate import random_graph

from . import generator

LETTERS = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"


def message_events(prng: Prng) -> tuple[list[str], list[list]]:
    """Two to four processes and 2 to 20 events (named a to t). A process only receives a message
    that was sent to it and not yet received, in any order, so messages can overtake each other."""
    p = 2 + prng.next_int(3)
    processes = [LETTERS[q] for q in range(p)]
    events: list[list] = []
    pending: list[int] = []  # messages sent but not received
    receivers: list[int] = []  # the receiver of each message
    for _ in range(2 + prng.next_int(19)):
        choice = prng.next_int(3)
        if choice == 0 and pending:
            m = pending.pop(prng.next_int(len(pending)))
            events.append(["receive", receivers[m], m])
        elif choice == 1:
            q = prng.next_int(p)
            r = (q + 1 + prng.next_int(p - 1)) % p
            receivers.append(r)
            pending.append(len(receivers) - 1)
            events.append(["send", q, r])
        else:
            events.append(["local", prng.next_int(p)])
    if not receivers:
        events[prng.next_int(len(events))] = ["send", 0, 1]
    return processes, events


@generator("systems/lamport-clocks")
def lamport_events(prng: Prng) -> dict:
    processes, events = message_events(prng)
    queries = []
    for _ in range(1 + prng.next_int(3)):
        a = prng.next_int(len(events) - 1)
        b = a + 1 + prng.next_int(len(events) - 1 - a)
        queries.append([a, b])  # the first event is the earlier one
    return {"processes": processes, "events": events, "queries": queries}


@generator("systems/vector-clocks")
def vector_events(prng: Prng) -> dict:
    processes, events = message_events(prng)
    queries = []
    for _ in range(1 + prng.next_int(3)):
        a = prng.next_int(len(events))
        b = (a + 1 + prng.next_int(len(events) - 1)) % len(events)
        queries.append([a, b])  # two different events, in either order
    return {"processes": processes, "events": events, "queries": queries}


def complete_graph(n: int, prefix: str) -> dict:
    return {"directed": False, "nodes": [{"label": f"{prefix}{i + 1}"} for i in range(n)],
            "edges": [[u, v] for u in range(n) for v in range(u + 1, n)]}


@generator("systems/raft-leader-election")
def raft_cluster(prng: Prng) -> dict:
    """Three to five servers with short or long timeouts, slow or fast messages, and up to two crashes
    of different servers that may come back."""
    n = 3 + prng.next_int(3)
    timeout = 3 + prng.next_int(6)
    ticks = 5 + prng.next_int(36)
    crashes = []
    servers = list(range(n))
    for _ in range(prng.next_int(3)):
        server = servers.pop(prng.next_int(len(servers)))
        down = 1 + prng.next_int(ticks)
        crashes.append([server, down, down + 1 + prng.next_int(15)])
    return {"graph": complete_graph(n, "S"), "seed": prng.next_int(1000), "timeout": timeout,
            "spread": 1 + prng.next_int(6), "heartbeat": 1 + prng.next_int(timeout - 1), "delay": 1 + prng.next_int(3),
            "ticks": ticks, "crashes": crashes}


@generator("systems/two-phase-commit")
def transaction(prng: Prng) -> dict:
    """One to four participants that mostly vote yes, sometimes no or not at all, and a coordinator
    that may crash before or after it decides."""
    n = 1 + prng.next_int(4)
    nodes = [{"label": "Coord"}] + [{"label": LETTERS[p]} for p in range(n)]
    votes = [["yes", "yes", "yes", "no", "silent"][prng.next_int(5)] for _ in range(n)]
    crash = ["none", "none", "before-decision", "after-decision"][prng.next_int(4)]
    return {"graph": {"directed": False, "nodes": nodes, "edges": [[0, p] for p in range(1, n + 1)]},
            "votes": votes, "timeout": 1 + prng.next_int(5), "crash": crash, "downtime": 1 + prng.next_int(5)}


@generator("systems/gossip-protocol")
def rumour(prng: Prng) -> dict:
    """A random graph of up to 12 nodes, not necessarily connected, with every mode, fanouts of 1 to
    3, and spreaders that may lose interest."""
    graph = random_graph(prng, max_nodes=12)
    return {"graph": graph, "seed": prng.next_int(1000), "source": prng.next_int(len(graph["nodes"])),
            "mode": ["push", "pull", "push-pull"][prng.next_int(3)], "fanout": 1 + prng.next_int(3),
            "stop": prng.next_int(4), "max_rounds": 1 + prng.next_int(20)}


@generator("systems/sliding-window-protocol")
def frames(prng: Prng) -> dict:
    """One to ten frames, windows of 1 to 5, and a few lost frames and acknowledgements. Timeouts can be
    shorter than a round trip, so frames are sometimes sent again before their acknowledgement is due."""
    n = 1 + prng.next_int(10)
    data = "".join(LETTERS[prng.next_int(26)] for _ in range(n))
    lost_frames = [[prng.next_int(n), 1 + prng.next_int(3)] for _ in range(prng.next_int(4))]
    lost_acks = [prng.next_int(n) for _ in range(prng.next_int(3))]
    return {"data": data, "window": 1 + prng.next_int(5), "delay": 1 + prng.next_int(3),
            "timeout": 1 + prng.next_int(10), "lost_frames": lost_frames, "lost_acks": lost_acks}


@generator("systems/tcp-congestion-control")
def round_trips(prng: Prng) -> dict:
    rtts = 1 + prng.next_int(30)
    timeouts = sorted({1 + prng.next_int(rtts) for _ in range(prng.next_int(3))})
    return {"rtts": rtts, "ssthresh": 2 + prng.next_int(39), "capacity": 1 + prng.next_int(40), "timeouts": timeouts,
            "variant": ["reno", "tahoe"][prng.next_int(2)]}


@generator("systems/distance-vector-routing")
def routers(prng: Prng) -> dict:
    """Up to seven routers with link costs of 1 to 9, an infinity of 10 to 20, and up to three link
    changes in increasing rounds: new costs, links going down, and links coming back."""
    graph = random_graph(prng, max_nodes=7, weighted=True)
    infinity = 10 + prng.next_int(11)
    changes = []
    edges = graph["edges"]
    round_ = 0
    for _ in range(prng.next_int(4) if edges else 0):
        round_ += prng.next_int(6)
        u, v, _ = edges[prng.next_int(len(edges))]
        cost = infinity if prng.next_int(3) == 0 else 1 + prng.next_int(9)
        changes.append([round_, u, v, cost])
    return {"graph": graph, "infinity": infinity, "watch": prng.next_int(len(graph["nodes"])), "changes": changes,
            "poisoned_reverse": prng.next_int(2) == 0, "max_rounds": 1 + prng.next_int(40)}
