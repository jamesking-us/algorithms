"""Retrograde analysis: solve a game graph backwards from the end. A position where the player to
move has no move is lost. Working back along the moves, a position with a move to a lost position
is won, and a position whose every move leads to a won position is lost; a counter of the moves
not yet known to lead to a won position finds those. Positions never labelled are draws: from them
neither player can force a result, and play can go on for ever."""

from algoviz import TracedGraph, Tracer

UNKNOWN, WON, LOST = 0, 1, 2  # for the player to move


def solve(g: TracedGraph, t: Tracer) -> list[int]:
    """The outcome of every position of the game graph `g`, whose edges are the moves."""
    n = g.size()
    predecessors: list[list[int]] = [[] for _ in range(n)]  # the positions with a move to each one
    unresolved = [0] * n  # moves from each position not yet known to lead to a won position
    for u, v, _ in g.edges():
        predecessors[v].append(u)
        unresolved[u] += 1
    outcome = [UNKNOWN] * n
    resolved = t.queue("resolved", of="game")
    for u in range(n):
        g.set_value(u, unresolved[u])
        if unresolved[u] == 0:  # no move at all: the player to move has lost
            outcome[u] = LOST
            g.mark_node(u, "rejected")
            resolved.push(u)
    while not resolved.empty():
        v = resolved.pop()
        for u in predecessors[v]:
            if outcome[u] != UNKNOWN:
                continue
            g.inspect(u, v)
            if outcome[v] == LOST:  # u can move to v and leave the opponent lost
                outcome[u] = WON
                g.mark_node(u, "done")
                g.mark_edge(u, v, "path")
                g.set_value(u, None)
                resolved.push(u)
            else:  # this move hands the opponent a win: one fewer move left to try
                unresolved[u] -= 1
                g.set_value(u, unresolved[u])
                if unresolved[u] == 0:
                    outcome[u] = LOST
                    g.mark_node(u, "rejected")
                    resolved.push(u)
    draws = 0
    for u in range(n):
        if outcome[u] == UNKNOWN:
            g.mark_node(u, "frontier")
            draws += 1
    if draws > 0:
        t.note(f"{draws} positions are never labelled: each keeps a move that avoids losing, so they are draws")
    else:
        t.note("Every position is labelled won or lost: this game has no draws")
    return outcome


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Won for the mover")
    t.legend("rejected", "Lost for the mover")
    t.legend("frontier", "Draw")
    t.legend("path", "Winning move")
    solve(t.graph("game", input["graph"]), t)
