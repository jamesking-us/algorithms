"""Rod cutting: cut a rod into pieces that sell for the most in total."""

from algoviz import TracedArray, Tracer


def rod_cutting(price: TracedArray, t: Tracer) -> list[int]:
    """price[k] is what a piece of length k sells for; price[0] is 0.

    Return the lengths of the pieces that earn the most from a rod of length price.size() - 1.
    """
    n = price.size() - 1
    dp = t.array("dp", [0] * (n + 1))  # dp[length]: the most a rod of that length can earn
    cut = t.array("cut", [0] * (n + 1))  # cut[length]: the piece to cut off first to earn it

    for length in range(1, n + 1):
        dp.pointer("length", length)
        best = -1
        best_piece = 0
        for piece in range(1, length + 1):
            sold = price.get(piece)
            rest = dp.get(length - piece)
            if sold + rest > best:
                best = sold + rest
                best_piece = piece
        dp.set(length, best)
        cut.set(length, best_piece)
    revenue = dp.get(n)
    t.set("revenue", revenue)

    # Walk back: cut off the recorded first piece, then do the same with what is left.
    pieces = []
    remaining = n
    while remaining > 0:
        piece = cut.get(remaining)
        cut.mark(remaining, "path")
        pieces.append(piece)
        remaining -= piece
    return pieces


def run(input: dict, t: Tracer) -> None:
    rod_cutting(t.array("price", [0] + input["prices"]), t)
