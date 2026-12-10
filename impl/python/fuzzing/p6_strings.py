"""Generators for the sixth group of string topics: the LCP array, Ukkonen's suffix tree, LZ78, wildcard matching and Earley parsing."""

from algoviz import Prng

from . import generator


def random_string(prng: Prng, alphabet: str, length: int) -> str:
    return "".join(alphabet[prng.next_int(len(alphabet))] for _ in range(length))


@generator("strings/kasai-lcp-array")
def kasai_text(prng: Prng) -> dict:
    """A non-empty text over a small alphabet, so that suffixes share long beginnings."""
    alphabet = ["a", "ab", "abc", "acgt"][prng.next_int(4)]
    return {"text": random_string(prng, alphabet, 1 + prng.next_int(14))}


@generator("strings/ukkonen-suffix-tree")
def ukkonen_text(prng: Prng) -> dict:
    """Up to nine characters over a small alphabet, then the end marker $."""
    alphabet = ["a", "ab", "abc"][prng.next_int(3)]
    return {"text": random_string(prng, alphabet, prng.next_int(10)) + "$"}


@generator("strings/lz78-compression")
def lz78_text(prng: Prng) -> dict:
    """A non-empty text over a small alphabet, so that phrases repeat and grow."""
    alphabet = ["A", "AB", "ABC", "ABCD"][prng.next_int(4)]
    return {"text": random_string(prng, alphabet, 1 + prng.next_int(20))}


def random_glob(prng: Prng, alphabet: str, length: int) -> str:
    """A pattern of letters, ? and *, with letters more likely than the wildcards."""
    pieces = alphabet + alphabet + "?*"
    return random_string(prng, pieces, length)


@generator("strings/wildcard-matching")
def wildcard_case(prng: Prng) -> dict:
    """A text and a pattern, often made from the text so that it matches, and one of the two methods."""
    alphabet = ["a", "ab", "abc"][prng.next_int(3)]
    text = random_string(prng, alphabet, prng.next_int(11))
    if text and prng.next_int(2) == 0:
        # Replace some characters by ? and some runs by *: the pattern then matches.
        pattern = ""
        i = 0
        while i < len(text):
            choice = prng.next_int(5)
            if choice == 0:
                run = 1 + prng.next_int(3)
                pattern += "*"
                i += run
            elif choice == 1:
                pattern += "?"
                i += 1
            else:
                pattern += text[i]
                i += 1
        if prng.next_int(3) == 0:
            pattern += "*"
    else:
        pattern = random_glob(prng, alphabet, prng.next_int(7))
    method = ["table", "greedy"][prng.next_int(2)]
    return {"text": text, "pattern": pattern, "method": method}


GRAMMARS = [
    [["E", "E+T"], ["E", "T"], ["T", "T*F"], ["T", "F"], ["F", "x"]],
    [["E", "E+E"], ["E", "E*E"], ["E", "x"]],
    [["S", "(S)S"], ["S", "()S"], ["S", "(S)"], ["S", "()"]],
    [["S", "aSb"], ["S", "ab"]],
    [["S", "AB"], ["A", "aA"], ["A", "a"], ["B", "bB"], ["B", "b"]],
]


def derive(prng: Prng, rules: list[list[str]], symbol: str, depth: int) -> str:
    """A random string the symbol derives, choosing the last rule for it once `depth` runs out."""
    if not ("A" <= symbol <= "Z"):
        return symbol
    choices = [body for head, body in rules if head == symbol]
    body = choices[-1] if depth == 0 else choices[prng.next_int(len(choices))]
    return "".join(derive(prng, rules, s, max(0, depth - 1)) for s in body)


@generator("strings/earley-parser")
def earley_case(prng: Prng) -> dict:
    """One of a few grammars, and a string it derives or a random string over its terminals."""
    rules = GRAMMARS[prng.next_int(len(GRAMMARS))]
    terminals = "".join(sorted({s for _, body in rules for s in body if not ("A" <= s <= "Z")}))
    if prng.next_int(2) == 0:
        words = derive(prng, rules, rules[0][0], 2 + prng.next_int(2))
        if len(words) > 9:
            words = words[:9]
        elif words and prng.next_int(3) == 0:
            at = prng.next_int(len(words))
            words = words[:at] + terminals[prng.next_int(len(terminals))] + words[at + 1:]
    else:
        words = random_string(prng, terminals, prng.next_int(8))
    return {"rules": rules, "input": words}
