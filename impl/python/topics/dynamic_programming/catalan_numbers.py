"""Catalan numbers: count the ways to write n matching pairs of brackets, from the counts for fewer pairs."""

from algoviz import Tracer


def bracket_sequences(pairs: int) -> list[str]:
    """Every sequence of matching brackets with this many pairs, written as "(" inside ")" after.

    They come grouped by how many pairs the first bracket encloses, as in the recurrence.
    """
    if pairs == 0:
        return [""]
    found = []
    for inside in range(pairs):
        for a in bracket_sequences(inside):
            for b in bracket_sequences(pairs - 1 - inside):
                found.append("(" + a + ")" + b)
    return found


def catalan(n: int, listed: int, t: Tracer) -> int:
    """Return C(n), the number of sequences of n matching bracket pairs, and list the sequences of `listed` pairs."""
    numbers = t.table("catalan", ["C"], [str(m) for m in range(n + 1)])  # catalan[m]: C(m)
    pair_labels = ["1 pair" if m == 1 else f"{m} pairs" for m in range(1, n + 1)]
    terms = t.table("terms", pair_labels, [str(i) for i in range(n)])
    # terms[m - 1][i]: the sequences of m pairs whose first bracket encloses i pairs, C(i) * C(m - 1 - i)
    numbers.set(0, 0, 1)  # one sequence with no brackets: the empty one

    for m in range(1, n + 1):
        total = 0
        for i in range(m):
            inside = numbers.get(0, i)  # what the first bracket encloses
            after = numbers.get(0, m - 1 - i)  # what follows it
            terms.set(m - 1, i, inside * after)
            total += inside * after
        numbers.set(0, m, total)
    t.set(f"C({n})", numbers.value(0, n))

    # Write out the sequences of `listed` pairs, one group of the recurrence at a time.
    for pairs_inside in range(listed):
        pairs_after = listed - 1 - pairs_inside
        group = t.text(f"({pairs_inside}){pairs_after}", "")  # named after its shape: ( inside ) after
        terms.mark(listed - 1, pairs_inside, "active")
        for a in bracket_sequences(pairs_inside):
            for b in bracket_sequences(pairs_after):
                separator = "" if group.size() == 0 else " "
                group.append(separator + "(" + a + ")" + b)
        terms.mark(listed - 1, pairs_inside, "done")
    return numbers.value(0, n)


def run(input: dict, t: Tracer) -> None:
    catalan(input["n"], input["list"], t)
