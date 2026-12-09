"""Gossip (epidemic) protocol: a rumour starts at one node. In every round each node that is still
spreading it tells a few neighbours chosen at random (push); in pull mode every node that has not
heard it asks a random neighbour. Nobody coordinates, yet on a well-connected network the rumour
reaches everyone in a number of rounds that grows like the logarithm of the size."""

from algoviz import Prng, TracedGraph, Tracer


def gossip(g: TracedGraph, t: Tracer, seed: int, source: int, mode: str, fanout: int, stop: int,
           max_rounds: int) -> list[int]:
    """Spread a rumour from source and return the round in which each node heard it (-1 if never).
    mode is "push", "pull" or "push-pull". Each spreader pushes to `fanout` random neighbours a
    round; with stop > 0, a spreader that finds it told someone who already knew loses interest
    with probability 1 / stop."""
    n = g.size()
    neighbours = [[] for _ in range(n)]
    for u, v, _ in g.edges():
        neighbours[u].append(v)
        neighbours[v].append(u)
    prng = Prng(seed)
    push = mode != "pull"
    pull = mode != "push"
    heard = [-1] * n  # the round each node heard the rumour
    spreading = [False] * n
    chart = t.plot("informed", ["informed"], "round", "nodes")

    heard[source] = 0
    spreading[source] = True
    g.mark_node(source, "done")
    g.set_value(source, 0)
    informed = 1
    chart.add("informed", 0, informed)
    rounds = 0
    while informed < n and rounds < max_rounds:
        if not pull and not any(spreading):
            break  # nobody is telling the rumour any more
        rounds += 1
        t.set("round", rounds)
        told = []  # nodes that heard it this round; they spread it from the next round on
        if push:
            for u in range(n):
                if not spreading[u] or not neighbours[u]:
                    continue
                for _ in range(fanout):
                    v = neighbours[u][prng.next_int(len(neighbours[u]))]
                    g.inspect(u, v)
                    if heard[v] == -1:
                        heard[v] = rounds
                        told.append(v)
                        g.mark_edge(u, v, "tree")
                        g.mark_node(v, "frontier")
                        g.set_value(v, rounds)
                    elif stop > 0 and prng.next_int(stop) == 0:
                        spreading[u] = False  # it already knew: lose interest
                        g.mark_node(u, "visited")
                        break
        if pull:
            for v in range(n):
                if heard[v] != -1 or not neighbours[v]:
                    continue
                u = neighbours[v][prng.next_int(len(neighbours[v]))]
                g.inspect(v, u)
                if heard[u] != -1 and heard[u] < rounds:  # u knew before this round began
                    heard[v] = rounds
                    told.append(v)
                    g.mark_edge(u, v, "tree")
                    g.mark_node(v, "frontier")
                    g.set_value(v, rounds)
        for v in told:
            spreading[v] = True
            g.mark_node(v, "done")
        informed += len(told)
        chart.add("informed", rounds, informed)

    if informed == n:
        t.note(f"Every node has heard the rumour after {rounds} rounds")
    else:
        t.note(f"{n - informed} of {n} nodes have not heard the rumour")
    return heard


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Informed")
    t.legend("frontier", "Just heard")
    t.legend("visited", "Lost interest")
    t.legend("tree", "Told")
    g = t.graph("network", input["graph"])
    gossip(g, t, input["seed"], input["source"], input["mode"], input["fanout"], input["stop"], input["max_rounds"])
