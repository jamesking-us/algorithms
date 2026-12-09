from algoviz import Prng

from . import generator


def between(prng: Prng, low: int, high: int) -> int:
    """A whole number from low to high inclusive."""
    return low + prng.next_int(high - low + 1)


@generator("dynamic-programming/huffman-coding")
def symbols_and_message(prng: Prng) -> dict:
    """One to nine symbols with small frequencies, so that equal weights are common, and a short message."""
    symbols = "abcdefghi"[: between(prng, 1, 9)]
    highest = [3, 9, 40][prng.next_int(3)]
    frequencies = [between(prng, 1, highest) for _ in symbols]
    message = "".join(symbols[prng.next_int(len(symbols))] for _ in range(prng.next_int(11)))
    return {"symbols": symbols, "frequencies": frequencies, "message": message}


@generator("recursion/karatsuba-multiplication")
def two_factors(prng: Prng) -> dict:
    """Two numbers of one to eight digits each; now and then a zero, a power of ten or a number of one repeated digit."""

    def factor() -> int:
        length = between(prng, 1, 8)
        choice = prng.next_int(8)
        if choice == 0:
            return 0
        if choice == 1:
            return 10 ** (length - 1)
        if choice == 2:
            return int(str(between(prng, 1, 9)) * length)
        return prng.next_int(10**length)

    return {"x": factor(), "y": factor()}


@generator("dynamic-programming/viterbi")
def hidden_markov_model(prng: Prng) -> dict:
    """Two or three states, two or three symbols and one to six observations; small costs, so that ties happen."""
    n = between(prng, 2, 3)
    m = between(prng, 2, 3)
    highest = [3, 30][prng.next_int(2)]
    return {
        "states": ["A", "B", "C"][:n],
        "symbols": ["x", "y", "z"][:m],
        "start": [prng.next_int(highest + 1) for _ in range(n)],
        "transition": [[prng.next_int(highest + 1) for _ in range(n)] for _ in range(n)],
        "emission": [[prng.next_int(highest + 1) for _ in range(m)] for _ in range(n)],
        "observations": [prng.next_int(m) for _ in range(between(prng, 1, 6))],
    }


@generator("dynamic-programming/optimal-binary-search-tree")
def keys_and_frequencies(prng: Prng) -> dict:
    """One to seven increasing keys; frequencies that are all equal, small or spread out."""
    n = between(prng, 1, 7)
    keys = []
    key = 0
    for _ in range(n):
        key += between(prng, 1, 12)
        keys.append(key)
    highest = [1, 4, 50][prng.next_int(3)]
    return {"keys": keys, "frequencies": [between(prng, 1, highest) for _ in range(n)]}


# Composites that fool some of the bases, Carmichael numbers, squares of Wieferich primes, and the largest primes in range.
SPECIAL = [9, 25, 121, 561, 703, 1105, 1729, 2047, 3277, 4033, 4681, 8321, 1194649, 1373653, 12327121, 25326001,
           2147483629, 2147483647]


@generator("mathematics/miller-rabin")
def number_to_test(prng: Prng) -> dict:
    """A number below 2^31: tiny, small, large, a known pseudoprime, or a product of two primes close together."""
    choice = prng.next_int(6)
    if choice == 0:
        return {"n": prng.next_int(12)}
    if choice == 1:
        return {"n": prng.next_int(2000)}
    if choice == 2:
        return {"n": SPECIAL[prng.next_int(len(SPECIAL))]}
    if choice == 3:
        k = between(prng, 1, 3000)  # (6k + 1)(12k + 1): often prime times prime, the shape of many pseudoprimes
        return {"n": (6 * k + 1) * (12 * k + 1)}
    return {"n": 2 * prng.next_int(2**30) + 1 if choice == 4 else prng.next_int(2**31)}


@generator("mathematics/gaussian-elimination")
def linear_system(prng: Prng) -> dict:
    """Two to four equations with small whole coefficients; one time in four a row is built from the others."""
    n = between(prng, 2, 4)
    highest = [2, 5][prng.next_int(2)]
    values = [[between(prng, -highest, highest) for _ in range(n)] + [between(prng, -9, 9)] for _ in range(n)]
    if prng.next_int(4) == 0:
        target, a, b = prng.next_int(n), prng.next_int(n), prng.next_int(n)
        if a != target and b != target:
            keep_right_side = prng.next_int(2) == 0  # the dependent row may agree with the others or contradict them
            for j in range(n if keep_right_side else n + 1):
                values[target][j] = values[a][j] + values[b][j]
    return {
        "system": {
            "values": values,
            "row_labels": [str(k + 1) for k in range(n)],
            "col_labels": ["w", "x", "y", "z"][4 - n :] + ["="],
        }
    }
