"""Coin change: the fewest coins that add up to an amount, built up from smaller amounts."""

from algoviz import TracedArray, Tracer


def coin_change(coins: TracedArray, amount: int, t: Tracer) -> list[int] | None:
    """Return a shortest list of coins that add up to amount, or None if no list does."""
    impossible = amount + 1  # every coin is worth at least 1, so no real answer uses this many
    dp = t.array("dp", [0] + [impossible] * amount)  # dp[a]: the fewest coins that make a
    used = t.array("used", [0] * (amount + 1))  # used[a]: the coin added last to make a

    for a in range(1, amount + 1):
        dp.pointer("amount", a)
        best = impossible
        best_coin = 0
        for k in range(coins.size()):
            coin = coins.get(k)
            if coin <= a:
                candidate = dp.get(a - coin) + 1  # make a - coin, then add this coin
                if candidate < best:
                    best = candidate
                    best_coin = coin
        if best < impossible:
            dp.set(a, best)
            used.set(a, best_coin)
        else:
            dp.mark(a, "rejected")

    fewest = dp.get(amount)
    if fewest == impossible:
        t.note("No combination of these coins makes the amount")
        return None
    t.set("fewest coins", fewest)

    # Walk back: each step removes the coin that was added last.
    chosen = []
    remaining = amount
    while remaining > 0:
        coin = used.get(remaining)
        used.mark(remaining, "path")
        chosen.append(coin)
        remaining -= coin
    return chosen


def run(input: dict, t: Tracer) -> None:
    coin_change(t.array("coins", input["coins"]), input["amount"], t)
