"""Sieve of Eratosthenes: find every prime up to n by crossing out the multiples of each prime."""

from algoviz import TracedGrid, Tracer


def sieve_of_eratosthenes(numbers: TracedGrid, t: Tracer, n: int) -> list[int]:
    """Return the primes up to n. The table shows 1..n in reading order, with 1 left blank."""
    crossed_out = [False] * (n + 1)
    primes = []
    for p in range(2, n + 1):
        if crossed_out[p]:
            continue  # p is a multiple of a smaller prime
        primes.append(p)
        t.set("p", p)
        numbers.mark_cell(p - 1, "done")  # nothing smaller divides p: it is prime
        for multiple in range(p * p, n + 1, p):  # smaller multiples have a smaller prime factor
            crossed_out[multiple] = True
            numbers.mark_cell(multiple - 1, "rejected")
    return primes


def run(input: dict, t: Tracer) -> None:
    sieve_of_eratosthenes(t.grid("numbers", input["numbers"]), t, input["n"])
