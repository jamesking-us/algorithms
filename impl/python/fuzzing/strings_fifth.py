"""Generators for the fifth group of string topics: parsing expressions, matching by backtracking, and building and minimising automata."""

from algoviz import Prng

from . import generator

LIMIT = 1 << 31  # every value an expression produces must fit in a 32-bit int

BINDING = {"+": 1, "-": 1, "*": 2, "^": 3}  # 4 for a lone digit or a parenthesised expression


def random_expression(prng: Prng, depth: int, operators: str) -> tuple[str, int, int]:
    """An expression of single digits: its text, its value, and how tightly its outermost operator binds.

    Parentheses are added where the grouping needs them, and sometimes where it does not. Raises
    ValueError if a value leaves the 32-bit range or an exponent is negative or large.
    """
    if depth == 0 or prng.next_int(3) == 0:
        digit = prng.next_int(10)
        return str(digit), digit, 4
    op = operators[prng.next_int(len(operators))]
    left, a, left_binding = random_expression(prng, depth - 1, operators)
    right, b, right_binding = random_expression(prng, depth - 1, operators)
    mine = BINDING[op]
    # ^ groups to the right, the others to the left: the other side needs parentheses at equal binding.
    if left_binding < mine or (left_binding == mine and op == "^") or prng.next_int(8) == 0:
        left = "(" + left + ")"
    if right_binding < mine or (right_binding == mine and op != "^") or prng.next_int(8) == 0:
        right = "(" + right + ")"
    if op == "+":
        value = a + b
    elif op == "-":
        value = a - b
    elif op == "*":
        value = a * b
    else:
        if b < 0 or b > 40:
            raise ValueError("exponent out of range")
        value = a**b
    if abs(value) >= LIMIT:
        raise ValueError("value out of range")
    return left + op + right, value, mine


def checked_expression(prng: Prng, operators: str) -> str:
    """A random expression whose every value fits in 32 bits, of depth 1 to 4."""
    while True:
        try:
            text, _, _ = random_expression(prng, 1 + prng.next_int(4), operators)
            return text
        except ValueError:
            continue


@generator("strings/shunting-yard")
def infix_expression(prng: Prng) -> dict:
    """An infix expression of digits with +, -, * and ^, and parentheses where needed and sometimes where not."""
    return {"expression": checked_expression(prng, "+-*^")}


@generator("strings/recursive-descent-parsing")
def expression_or_near_miss(prng: Prng) -> dict:
    """An expression of digits with +, - and *, or, a quarter of the time, one with a character dropped, doubled or slipped in."""
    expression = checked_expression(prng, "+-*")
    if prng.next_int(4) > 0:
        return {"expression": expression}
    at = prng.next_int(len(expression) + 1)
    change = prng.next_int(3)
    if change == 0:
        return {"expression": expression[:at] + expression[at + 1 :]}
    if change == 1 and at < len(expression):
        return {"expression": expression[:at] + expression[at] + expression[at:]}
    return {"expression": expression[:at] + "()+-*7"[prng.next_int(6)] + expression[at:]}


def random_string(prng: Prng, alphabet: str, length: int) -> str:
    return "".join(alphabet[prng.next_int(len(alphabet))] for _ in range(length))


def random_pattern(prng: Prng, alphabet: str) -> str:
    """One to five pieces, each a letter or `.`, most of them followed by *, + or ?."""
    pieces = ""
    for _ in range(1 + prng.next_int(5)):
        atom = (alphabet + ".")[prng.next_int(len(alphabet) + 1)]
        pieces += atom + ["", "*", "+", "?"][prng.next_int(4)]
    return pieces


def text_from_pattern(prng: Prng, pattern: str, alphabet: str) -> str:
    """A text the pattern matches: each piece produces a fitting number of characters."""
    text = ""
    k = 0
    while k < len(pattern):
        atom = pattern[k]
        op = pattern[k + 1] if k + 1 < len(pattern) and pattern[k + 1] in "*+?" else ""
        count = {"": 1, "?": prng.next_int(2), "*": prng.next_int(3), "+": 1 + prng.next_int(2)}[op]
        for _ in range(count):
            text += atom if atom != "." else alphabet[prng.next_int(len(alphabet))]
        k += 2 if op else 1
    return text


@generator("strings/suffix-automaton")
def text_with_repeats(prng: Prng) -> dict:
    """A text of up to 12 characters over one to four letters, so that substrings repeat and states get cloned."""
    alphabet = ["a", "ab", "abc", "abcd"][prng.next_int(4)]
    return {"text": random_string(prng, alphabet, prng.next_int(13))}


def random_letters(prng: Prng, alphabet: str) -> str:
    """A random non-empty subset of the alphabet, in alphabetical order."""
    while True:
        letters = "".join(c for c in alphabet if prng.next_int(2) == 0)
        if letters:
            return letters


def positions(n: int) -> list[list[float]]:
    """Places for n states: left to right, alternately high and low."""
    return [[round(0.08 + 0.84 * k / max(1, n - 1), 3), 0.3 if k % 2 == 0 else 0.7] for k in range(n)]


@generator("strings/subset-construction")
def random_nfa(prng: Prng) -> dict:
    """An NFA of two to six states over a or a and b: arrows with one or more letters or none (ε), some loops."""
    n = 2 + prng.next_int(5)
    alphabet = ["a", "ab"][prng.next_int(2)]
    edges = []
    for u in range(n):
        for v in range(n):
            roll = prng.next_int(8)
            if roll < 2:
                edges.append([u, v, ""])
            elif roll < 4:
                edges.append([u, v, random_letters(prng, alphabet)])
    accept = [s for s in range(n) if prng.next_int(3) == 0] or [n - 1]
    return {"nodes": positions(n), "edges": edges, "start": 0, "accept": accept}


@generator("strings/dfa-minimisation")
def random_dfa(prng: Prng) -> dict:
    """A complete DFA of two to seven states over a and b, or a and b and c: random transitions, so that some
    states are equivalent and some cannot be reached."""
    n = 2 + prng.next_int(6)
    alphabet = ["ab", "abc"][prng.next_int(2)]
    arrows: dict[tuple[int, int], str] = {}
    for u in range(n):
        for letter in alphabet:
            v = prng.next_int(n)
            arrows[(u, v)] = arrows.get((u, v), "") + letter
    accept = [s for s in range(n) if prng.next_int(2) == 0]
    edges = [[u, v, letters] for (u, v), letters in arrows.items()]
    return {"nodes": positions(n), "edges": edges, "start": 0, "accept": accept}


@generator("strings/backtracking-regex")
def pattern_and_text(prng: Prng) -> dict:
    """A pattern over two or three letters and a short text: one it matches, the same with a slip, or a random one."""
    alphabet = ["ab", "abc"][prng.next_int(2)]
    pattern = random_pattern(prng, alphabet)
    choice = prng.next_int(3)
    if choice == 0:
        return {"regex": pattern, "text": random_string(prng, alphabet, prng.next_int(7))}
    text = text_from_pattern(prng, pattern, alphabet)
    if choice == 1 and text:
        at = prng.next_int(len(text))
        text = text[:at] + alphabet[prng.next_int(len(alphabet))] + text[at + 1 :]
    return {"regex": pattern, "text": text}
