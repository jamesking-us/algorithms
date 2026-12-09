from algoviz import Prng

from . import generator


def between(prng: Prng, low: int, high: int) -> int:
    """A whole number from low to high inclusive."""
    return low + prng.next_int(high - low + 1)


def letters(prng: Prng, alphabet: str, low: int, high: int) -> str:
    """A string of low to high characters drawn from the alphabet."""
    return "".join(alphabet[prng.next_int(len(alphabet))] for _ in range(between(prng, low, high)))


def intervals(prng: Prng, count: int) -> tuple[list[int], list[int]]:
    """Intervals on a short day, so that overlaps, shared ends and touching ends are common."""
    starts = [between(prng, 0, 12) for _ in range(count)]
    return starts, [start + between(prng, 1, 6) for start in starts]


@generator("dynamic-programming/weighted-interval-scheduling")
def valued_jobs(prng: Prng) -> dict:
    starts, finishes = intervals(prng, between(prng, 1, 9))
    return {"starts": starts, "finishes": finishes, "values": [between(prng, 1, 9) for _ in starts]}


@generator("dynamic-programming/interval-partitioning")
def lectures(prng: Prng) -> dict:
    starts, finishes = intervals(prng, between(prng, 1, 10))
    return {"starts": starts, "finishes": finishes}


@generator("dynamic-programming/job-sequencing")
def jobs_with_deadlines(prng: Prng) -> dict:
    """Up to eight jobs with near deadlines, so that many compete for the same slots; profits repeat."""
    count = between(prng, 1, 8)
    return {"deadlines": [between(prng, 1, 5) for _ in range(count)],
            "profits": [between(prng, 1, 12) for _ in range(count)]}


@generator("dynamic-programming/needleman-wunsch", "dynamic-programming/smith-waterman")
def scored_strings(prng: Prng) -> dict:
    """Two short DNA strings, sometimes empty for global alignment, and a scoring scheme."""
    low = 0 if prng.next_int(4) == 0 else 1
    return {
        "a": letters(prng, "ACGT", low, 8),
        "b": letters(prng, "ACGT", low, 8),
        "match": between(prng, 1, 3),
        "mismatch": -between(prng, 1, 3),
        "gap": -between(prng, 1, 3),
    }


@generator("dynamic-programming/dynamic-time-warping")
def two_series(prng: Prng) -> dict:
    return {"a": [between(prng, 0, 9) for _ in range(between(prng, 1, 8))],
            "b": [between(prng, 0, 9) for _ in range(between(prng, 1, 8))]}


@generator("dynamic-programming/cyk-parsing")
def grammar_and_sentence(prng: Prng) -> dict:
    """A random grammar in Chomsky normal form over a and b, and a sentence of one to six characters."""
    nonterminals = ["S", "A", "B", "C"][: between(prng, 2, 4)]
    binary = []
    for _ in range(between(prng, 1, 6)):
        rule = [nonterminals[prng.next_int(len(nonterminals))] for _ in range(3)]
        if rule not in binary:
            binary.append(rule)
    unary = []
    for _ in range(between(prng, 1, 4)):
        rule = [nonterminals[prng.next_int(len(nonterminals))], "ab"[prng.next_int(2)]]
        if rule not in unary:
            unary.append(rule)
    return {"nonterminals": nonterminals, "binary": binary, "unary": unary, "sentence": letters(prng, "ab", 1, 6)}


@generator("dynamic-programming/shortest-common-supersequence")
def two_strings(prng: Prng) -> dict:
    alphabet = "AB" if prng.next_int(2) == 0 else "ABCDE"
    return {"a": letters(prng, alphabet, 0, 7), "b": letters(prng, alphabet, 0, 7)}
