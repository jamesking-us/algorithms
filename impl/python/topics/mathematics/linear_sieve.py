"""Linear sieve (Euler's sieve): find every prime up to n, crossing out each composite exactly once.

Every composite c is p·i for exactly one pair in which p is the smallest prime factor of c. The sieve
visits each i in turn and crosses out p·i for the primes p found so far, stopping at the first p that
divides i: beyond it, p·i would have a smaller prime factor than p, and some other i will cross it out.
Each number's smallest prime factor is recorded on the way.
"""

from algoviz import TracedArray, TracedGrid, Tracer


def linear_sieve(numbers: TracedGrid, factors: TracedGrid, primes: TracedArray, t: Tracer, n: int) -> list[int]:
    """Return the primes up to n. Both tables show 1..n in reading order, with 1 left blank; factors
    receives the smallest prime factor of every number, and primes fills from the left."""
    smallest = [0] * (n + 1)  # 0: not crossed out yet
    found = 0
    crossings = 0
    for i in range(2, n + 1):
        if smallest[i] == 0:  # nothing crossed i out: it is prime
            smallest[i] = i
            numbers.mark_cell(i - 1, "done")
            factors.set_cell(i - 1, i)
            primes.set(found, i)
            found += 1
        numbers.mark_cell(i - 1, "active")
        stopped_at = -1
        for k in range(found):
            p = primes.get(k)
            if p * i > n:
                break  # every later product is larger still
            smallest[p * i] = p  # p is no larger than the smallest prime factor of i, so it is that of p·i
            crossings += 1
            numbers.mark_cell(p * i - 1, "rejected")
            factors.set_cell(p * i - 1, p)
            if i % p == 0:
                stopped_at = k
                primes.mark(k, "pivot")
                break  # a larger prime q would give q·i, whose smallest factor is p, not q
        if stopped_at >= 0:
            primes.mark(stopped_at, "idle")
        numbers.mark_cell(i - 1, "done" if smallest[i] == i else "rejected")
    t.note(f"{found} primes, and {crossings} crossings for the {n - 1 - found} composites: each crossed out once")
    return [primes.peek(k) for k in range(found)]


def eratosthenes_crossings(times: TracedGrid, t: Tracer, n: int) -> int:
    """For comparison: run the sieve of Eratosthenes, counting in times how often each number is crossed out."""
    crossed = [0] * (n + 1)
    total = 0
    for p in range(2, n + 1):
        if crossed[p] > 0:
            continue
        t.set("p", p)
        for multiple in range(p * p, n + 1, p):  # every prime crosses out all its multiples
            crossed[multiple] += 1
            total += 1
            times.set_cell(multiple - 1, crossed[multiple])
            if crossed[multiple] > 1:
                times.mark_cell(multiple - 1, "frontier")  # crossed out again
    t.note(f"Eratosthenes crosses out {total} times: numbers with several prime factors are hit once by each")
    return total


def prime_count(n: int) -> int:
    """How many primes there are up to n, so that the primes array has a slot for each."""
    composite = [False] * (n + 1)
    count = 0
    for i in range(2, n + 1):
        if not composite[i]:
            count += 1
            for multiple in range(i * i, n + 1, i):
                composite[multiple] = True
    return count


def layout(n: int, columns: int) -> list[list[int | None]]:
    """1..n in rows of the given width, with 1 left blank."""
    rows = []
    for start in range(1, n + 1, columns):
        rows.append([value if value > 1 else None for value in range(start, min(start + columns, n + 1))]
                    + [None] * max(0, start + columns - n - 1))
    return rows


def run(input: dict, t: Tracer) -> None:
    t.legend("pivot", "Divides i")
    n = input["n"]
    columns = input["columns"]
    numbers = t.grid("numbers", {"values": layout(n, columns)})
    row_labels = [str(r * columns) for r in range((n + columns - 1) // columns)]
    col_labels = [str(c + 1) for c in range(columns)]  # the number in a cell is its row label plus its column label
    factors = t.table("smallest factor", row_labels, col_labels)
    primes = t.array("primes", [0] * prime_count(n))
    primes.extent(0, primes.size())
    linear_sieve(numbers, factors, primes, t, n)
    if input.get("compare", False):
        t.legend("frontier", "Crossed again")
        times = t.table("Eratosthenes crossings", row_labels, col_labels)
        eratosthenes_crossings(times, t, n)