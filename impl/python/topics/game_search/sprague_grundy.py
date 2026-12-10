"""Sprague-Grundy theory for a subtraction game: a move takes one of a fixed set of amounts from a
heap. The Grundy number of a heap is the mex (minimum excluded value) of the Grundy numbers one
move away, and a sum of heaps is lost for the player to move exactly when the XOR of their Grundy
numbers is 0."""

from algoviz import TracedArray, Tracer


def grundy_numbers(moves: list[int], largest: int, t: Tracer) -> TracedArray:
    """The Grundy number of every heap size from 0 to `largest`. Row n of the `reached` table
    shows which Grundy numbers the moves from a heap of n reach, and by which move."""
    grundy = t.array("grundy", [0] * (largest + 1))
    # A heap has at most len(moves) options, so its Grundy number is at most len(moves).
    reached = t.table("reached", [str(n) for n in range(largest + 1)], [str(g) for g in range(len(moves) + 1)])
    for n in range(largest + 1):
        grundy.pointer("n", n)
        seen = [False] * (len(moves) + 1)
        for s in moves:
            if s <= n:
                g = grundy.get(n - s)  # the heap left after taking s
                if not seen[g]:
                    seen[g] = True
                    reached.set_text(n, g, f"-{s}")
        mex = 0
        while seen[mex]:
            mex += 1
        reached.mark(n, mex, "target")
        grundy.set(n, mex)
        if mex == 0:
            grundy.mark(n, "rejected")  # every move from here reaches a heap with Grundy number > 0
    grundy.pointer("n", -1)
    return grundy


def winning_move(moves: list[int], heaps: TracedArray, grundy: TracedArray, t: Tracer) -> int:
    """XOR the Grundy numbers of the heaps. If the XOR is not 0, make a move that brings it to 0
    and return the heap it was made on; otherwise return -1: every move loses."""
    total = 0
    for i in range(heaps.size()):
        size = heaps.get(i)
        g = grundy.get(size)
        total ^= g
        t.set("XOR", total)
    if total == 0:
        t.note("The XOR is 0: whatever the player to move does, the opponent can bring it back to 0. This is lost")
        return -1
    for i in range(heaps.size()):
        size = heaps.peek(i)
        g = grundy.peek(size)
        want = g ^ total  # the Grundy number this heap must have to make the XOR 0
        if want < g:  # the mex property guarantees a move to every smaller Grundy number
            for s in moves:
                if s <= size and grundy.get(size - s) == want:
                    heaps.set(i, size - s)
                    heaps.mark(i, "path")
                    t.set("XOR", 0)
                    t.note(f"Take {s} from heap {i}: its Grundy number goes from {g} to {want} and the XOR to 0")
                    return i
    return -1  # unreachable when the XOR is not 0


def run(input: dict, t: Tracer) -> None:
    t.legend("target", "Mex")
    t.legend("rejected", "Lost for the mover")
    t.legend("path", "Winning move")
    moves = input["moves"]
    heaps = t.array("heaps", input["heaps"])
    grundy = grundy_numbers(moves, max(input["heaps"]), t)
    winning_move(moves, heaps, grundy, t)
