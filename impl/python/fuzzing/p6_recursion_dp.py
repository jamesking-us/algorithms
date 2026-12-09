from algoviz import Prng

from . import generator


@generator("recursion/josephus-problem")
def circle(prng: Prng) -> dict:
    """1 to 12 people; k from 1 to 9, so it is sometimes larger than the circle."""
    return {"n": 1 + prng.next_int(12), "k": 1 + prng.next_int(9)}


@generator("recursion/ackermann-function")
def ackermann_arguments(prng: Prng) -> dict:
    """m from 0 to 2 with n from 0 to 4, or m = 3 with n of 0 or 1: at most a few hundred calls."""
    m = prng.next_int(4)
    n = prng.next_int(2) if m == 3 else prng.next_int(5)
    return {"m": m, "n": n}


@generator("recursion/balanced-parentheses")
def pairs(prng: Prng) -> dict:
    """0 to 4 pairs, pruned as the brackets go; or 0 to 3 pairs checked only at the end."""
    if prng.next_int(4) == 0:
        return {"n": prng.next_int(4), "prune": False}
    return {"n": prng.next_int(5)}


@generator("recursion/word-search")
def letters_and_word(prng: Prng) -> dict:
    """A 1-by-1 to 4-by-4 grid over two or three letters, and a word of 1 to 5 letters.

    Half the time the word is read off a random walk in the grid (which may revisit a cell, so the word
    is not always there); otherwise its letters are random.
    """
    rows = 1 + prng.next_int(4)
    cols = 1 + prng.next_int(4)
    alphabet = "ABC"[: 2 + prng.next_int(2)]
    grid = ["".join(alphabet[prng.next_int(len(alphabet))] for _ in range(cols)) for _ in range(rows)]
    length = 1 + prng.next_int(5)
    if prng.next_int(2) == 0:
        r, c = prng.next_int(rows), prng.next_int(cols)
        word = ""
        for _ in range(length):
            word += grid[r][c]
            dr, dc = [(-1, 0), (0, 1), (1, 0), (0, -1)][prng.next_int(4)]
            if 0 <= r + dr < rows and 0 <= c + dc < cols:
                r, c = r + dr, c + dc
    else:
        word = "".join(alphabet[prng.next_int(len(alphabet))] for _ in range(length))
    return {"grid": grid, "word": word}


@generator("dynamic-programming/longest-bitonic-subsequence")
def bitonic_values(prng: Prng) -> dict:
    """1 to 12 values from -20 to 20; one time in three from a narrow range, so that many are equal."""
    n = 1 + prng.next_int(12)
    spread = 3 if prng.next_int(3) == 0 else 20
    return {"values": [prng.next_int(2 * spread + 1) - spread for _ in range(n)]}


@generator("dynamic-programming/maximal-square")
def zero_one_matrix(prng: Prng) -> dict:
    """A 1-by-1 to 7-by-7 matrix of 0s and 1s, with 1s from a tenth to all of the time."""
    rows = 1 + prng.next_int(7)
    cols = 1 + prng.next_int(7)
    density = 1 + prng.next_int(10)  # out of 10
    return {"matrix": {"values": [[1 if prng.next_int(10) < density else 0 for _ in range(cols)] for _ in range(rows)]}}


@generator("dynamic-programming/partition-problem")
def positive_values(prng: Prng) -> dict:
    """1 to 7 values from 1 to 9; one time in three the last is adjusted so that the total is even."""
    n = 1 + prng.next_int(7)
    values = [1 + prng.next_int(9) for _ in range(n)]
    if prng.next_int(3) == 0 and sum(values) % 2 == 1:
        values[-1] = values[-1] + 1 if values[-1] < 9 else values[-1] - 1
    return {"values": values}


@generator("dynamic-programming/boolean-parenthesization")
def expression(prng: Prng) -> dict:
    """1 to 7 operands, each T or F, joined by random operators from &, | and ^."""
    n = 1 + prng.next_int(7)
    text = "TF"[prng.next_int(2)]
    for _ in range(n - 1):
        text += "&|^"[prng.next_int(3)] + "TF"[prng.next_int(2)]
    return {"expression": text}


@generator("dynamic-programming/box-stacking")
def boxes(prng: Prng) -> dict:
    """1 to 4 boxes with sides from 1 to 9; one time in four every box is a cube."""
    count = 1 + prng.next_int(4)
    cubes = prng.next_int(4) == 0
    found = []
    for _ in range(count):
        if cubes:
            side = 1 + prng.next_int(9)
            found.append([side, side, side])
        else:
            found.append([1 + prng.next_int(9), 1 + prng.next_int(9), 1 + prng.next_int(9)])
    return {"boxes": found}
