"""Online algorithms decide without seeing the future, and are judged by their competitive ratio: how much
worse they can do than the best decision made in hindsight. Ski rental (rent until the rent paid would reach
the price, then buy), the secretary problem (watch the first n/e candidates, then take the first better one)
and paging (least recently used against Belady's offline optimum)."""

import math

from algoviz import Prng, Tracer, fmath


def decimal(value: float) -> str:
    """The number to two decimal places without trailing zeros, written the same way in every language."""
    hundredths = math.floor(abs(value) * 100.0 + 0.5)
    text = str(hundredths // 100)
    if hundredths % 100 != 0:
        text += "." + str(hundredths % 100 // 10)
        if hundredths % 10 != 0:
            text += str(hundredths % 10)
    return "-" + text if value < 0.0 and hundredths > 0 else text


# -- Ski rental --------------------------------------------------------------------------------------


def break_even_cost(days: int, price: int) -> int:
    """What renting at 1 a day and buying on the day the rent would reach the price costs over a season."""
    return days if days < price else price - 1 + price


def ski_rental(input: dict, t: Tracer) -> None:
    price = input["price"]
    days = input["days"]
    t.set("price", price)
    chart = t.plot("cost", ["rent, then buy", "best in hindsight"], "day", "cost so far",
                   steps=["rent, then buy", "best in hindsight"])
    t.note(f"Skis cost {price} to buy or 1 a day to rent, and nobody knows how long the season will last. "
           "Rent until the rent paid plus one more day would reach the price, then buy")
    paid = 0
    owned = False
    for day in range(1, days + 1):
        t.set("day", day)
        if not owned:
            if paid + 1 < price:
                paid += 1
                t.set("decision", "rent")
            else:
                paid += price
                owned = True
                t.set("decision", "buy")
                t.note(f"Day {day}: {day - 1} days of rent plus one more would reach the price, so buy")
        chart.add("rent, then buy", day, paid)
        chart.add("best in hindsight", day, min(day, price))
    best = min(days, price)
    t.note(f"The season lasted {days} days. Knowing that, the best choice costs {best}; the rule paid {paid}, "
           f"{decimal(paid / best)} times as much")
    # The same rule against every season the future might bring.
    ratios = t.plot("ratio", ["rent, then buy", "buy on day 1", "always rent"], "season length (days)",
                    "cost / best in hindsight", log_y=True)
    ratios.reference("twice the best", 2)
    for length in range(1, 3 * price + 1):
        hindsight = min(length, price)
        ratios.add("rent, then buy", length, break_even_cost(length, price) / hindsight)
        ratios.add("buy on day 1", length, price / hindsight)
        ratios.add("always rent", length, length / hindsight)
    t.note(f"Whatever the season, the rule pays at most {decimal((2 * price - 1) / price)} times the best: it is "
           f"2-competitive. Buying at once can pay {price} times the best, and renting has no limit at all")


# -- The secretary problem -----------------------------------------------------------------------------


def hire(scores: list[int], skip: int) -> int:
    """Watch the first `skip` candidates without hiring, then hire the first who beats them all (or the last).
    Returns the position hired."""
    best_seen = 0
    for i in range(skip):
        best_seen = max(best_seen, scores[i])
    for i in range(skip, len(scores)):
        if scores[i] > best_seen:
            return i
    return len(scores) - 1


def secretary(input: dict, t: Tracer) -> None:
    n = input["n"]
    trials = input["trials"]
    prng = Prng(input["seed"])
    skip = int(n * fmath.exp(-1.0))  # n / e, rounded down
    order = list(range(1, n + 1))  # scores: n is the best candidate
    prng.shuffle(order)
    candidates = t.array("candidates", order)
    t.set("skip", skip)
    t.note(f"{n} candidates arrive one at a time, and each must be hired or turned away on the spot. "
           f"Watch the first {skip} (n / e) without hiring, then hire the first who beats all of them")
    candidates.range("watched", 0, skip - 1)
    best_seen = 0
    best_at = -1
    for i in range(skip):
        candidates.pointer("now", i)
        score = candidates.get(i)
        if score > best_seen:
            best_seen = score
            best_at = i
    candidates.pointer("now", -1)
    if best_at >= 0:
        candidates.mark(best_at, "pivot")
        t.set("best watched", best_seen)
    hired = n - 1
    for i in range(skip, n):
        candidates.pointer("now", i)
        score = candidates.get(i)
        if score > best_seen:
            hired = i
            break
        candidates.mark(i, "rejected")
    candidates.pointer("now", -1)
    candidates.mark(hired, "target")
    top = order.index(n)
    if hired == top:
        t.note(f"Hired the candidate at position {hired + 1}, the best of all {n}")
    else:
        candidates.mark(top, "path")
        t.note(f"Hired the candidate at position {hired + 1}, scoring {order[hired]}; the best, {n}, was at position {top + 1}")
    # Monte Carlo: how often each rule hires the very best, over many random orders.
    chart = t.plot("chance of hiring the best", ["observed"], "candidates watched first", "fraction of trials",
                   y_range=(0, 1))
    chart.reference("1/e", fmath.exp(-1.0))
    best_wins = 0
    best_skip = 0
    for watched in range(n):
        wins = 0
        for _ in range(trials):
            prng.shuffle(order)
            if order[hire(order, watched)] == n:
                wins += 1
        chart.add("observed", watched, wins / trials)
        if wins > best_wins:
            best_wins = wins
            best_skip = watched
    t.note(f"Over {trials} random orders for each rule, watching {best_skip} first did best, hiring the very best "
           f"candidate in {best_wins} of {trials}. As n grows the best rule watches n / e and wins with "
           "probability 1/e, whatever the scores")


# -- Paging ------------------------------------------------------------------------------------------


def adversary_requests(pages: int, frames: int, count: int) -> str:
    """Requests chosen by someone who watches LRU's frames and always asks for a page it does not hold."""
    held: list[int] = []  # LRU order: least recently used first
    requests = ""
    for _ in range(count):
        page = next(p for p in range(pages) if p not in held)
        requests += chr(ord("A") + page)
        if len(held) == frames:
            held.pop(0)
        held.append(page)
    return requests


def next_use(requests: str, now: int, page: str) -> int:
    """The next position after `now` at which the page is requested, or len(requests) if never."""
    for i in range(now + 1, len(requests)):
        if requests[i] == page:
            return i
    return len(requests)


def paging(input: dict, t: Tracer) -> None:
    frames = input["frames"]
    if "requests" in input:
        requests = input["requests"]
    else:
        requests = adversary_requests(frames + 1, frames, input["adversary"])
    text = t.text("requests", requests)
    table = t.table("frames", ["LRU", "Belady"], [f"frame {f + 1}" for f in range(frames)])
    chart = t.plot("faults", ["LRU", "Belady"], "request", "faults so far", steps=["LRU", "Belady"])
    held = [["" for _ in range(frames)] for _ in range(2)]  # the page in each frame, per policy
    last_used = [0] * frames  # for LRU
    faults = [0, 0]
    loaded = [-1, -1]  # the frame each policy loaded last, to unmark it
    if "requests" in input:
        t.note(f"LRU evicts the page used longest ago. Belady evicts the page needed furthest in the future, "
               f"which only an offline policy can know")
    else:
        t.note(f"The requests come from an adversary who watches LRU and always asks for the one page of {frames + 1} "
               f"it does not hold. Belady sees the whole list in advance")
    for now in range(len(requests)):
        text.pointer("now", now)
        page = text.get(now)
        for policy in range(2):
            frame = -1
            for f in range(frames):
                if held[policy][f] == page:
                    frame = f
            if frame == -1:
                faults[policy] += 1
                frame = choose_victim(held[policy], last_used, requests, now, policy)
                if loaded[policy] >= 0:
                    table.mark(policy, loaded[policy], "idle")
                held[policy][frame] = page
                table.set_text(policy, frame, page)
                table.mark(policy, frame, "target")
                loaded[policy] = frame
            if policy == 0:
                last_used[frame] = now + 1
        chart.add("LRU", now + 1, faults[0])
        chart.add("Belady", now + 1, faults[1])
    text.pointer("now", -1)
    t.set("LRU faults", faults[0])
    t.set("Belady faults", faults[1])
    t.note(f"LRU faulted {faults[0]} times and Belady {faults[1]}. With {frames} frames no online policy can promise "
           f"better than {frames} times Belady's count, and LRU keeps within that")


def choose_victim(held: list[str], last_used: list[int], requests: str, now: int, policy: int) -> int:
    """An empty frame if there is one; otherwise LRU's or Belady's choice of page to evict."""
    for f in range(len(held)):
        if held[f] == "":
            return f
    victim = 0
    for f in range(1, len(held)):
        if policy == 0:
            if last_used[f] < last_used[victim]:
                victim = f
        elif next_use(requests, now, held[f]) > next_use(requests, now, held[victim]):
            victim = f
    return victim


def run(input: dict, t: Tracer) -> None:
    problem = input["problem"]
    if problem == "ski rental":
        ski_rental(input, t)
    elif problem == "secretary":
        t.legend("pivot", "Best watched")
        t.legend("target", "Hired")
        t.legend("rejected", "Turned away")
        t.legend("path", "Best of all")
        secretary(input, t)
    else:
        t.legend("target", "Just loaded")
        paging(input, t)
