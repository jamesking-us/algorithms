import ast

from algoviz import Prng

from . import generator

WORDS = ["cat", "dog", "owl", "emu", "yak", "data", "fox", "gnu", "the", "and"]
TOOLS = ["read", "edit", "grep", "ls", "test", "git", "sed", "curl", "E404", "E500"]
FUNCTIONS = ["max", "min", "abs"]


@generator("strings/asymmetric-numeral-systems")
def ans_message(prng: Prng) -> dict:
    """Two to five symbols with frequencies adding up to 16 or 32, and a message of one to sixteen of them."""
    count = 2 + prng.next_int(4)
    total = 16 if prng.next_int(2) == 0 else 32
    freqs = [1] * count
    for _ in range(total - count):
        freqs[prng.next_int(count)] += 1
    symbols = "ABCDE"[:count]
    message = ""
    for _ in range(1 + prng.next_int(16)):
        slot = prng.next_int(total)  # drawn from the model, so likely symbols are common
        s = 0
        while slot >= freqs[s]:
            slot -= freqs[s]
            s += 1
        message += symbols[s]
    return {"symbols": symbols, "freqs": freqs, "message": message}


def increasing_ids(prng: Prng, count: int, top: int) -> list[int]:
    chosen: set[int] = set()
    while len(chosen) < count:
        chosen.add(1 + prng.next_int(top))
    return sorted(chosen)


@generator("searching/compressed-posting-lists")
def posting_lists(prng: Prng) -> dict:
    """Two lists of one to twenty ids below 400, sometimes dense, sometimes one much shorter than the other."""
    words = list(WORDS)
    prng.shuffle(words)
    lists = []
    for w in range(2):
        count = 1 + prng.next_int(20)
        top = count + prng.next_int(4) if prng.next_int(3) == 0 else count + prng.next_int(400 - count)
        lists.append({"word": words[w], "ids": increasing_ids(prng, count, top)})
    return {"block_bits": 2 + prng.next_int(3), "lists": lists}


def oracle_value(source: str) -> int | None:
    """The value of an expression by Python's own parser (with ** for ^), or None if any step leaves the
    safe range: a negative or large exponent, or a value far from zero."""

    def value(node: ast.AST) -> int:
        if isinstance(node, ast.Expression):
            return value(node.body)
        if isinstance(node, ast.Constant):
            return node.value
        if isinstance(node, ast.UnaryOp):
            return -value(node.operand)
        if isinstance(node, ast.Call):
            arguments = [value(argument) for argument in node.args]
            name = node.func.id
            if name == "abs":
                if len(arguments) != 1:
                    raise ValueError("abs takes one argument")
                return abs(arguments[0])
            return max(arguments) if name == "max" else min(arguments)
        a = value(node.left)
        b = value(node.right)
        if isinstance(node.op, ast.Pow):
            if b < 0 or b > 6:
                raise ValueError("exponent out of range")
            result = a**b
        elif isinstance(node.op, ast.Add):
            result = a + b
        elif isinstance(node.op, ast.Sub):
            result = a - b
        else:
            result = a * b
        if abs(result) > 1_000_000:
            raise ValueError("too large")
        return result

    try:
        return value(ast.parse(source.replace("^", "**"), mode="eval"))
    except ValueError:
        return None


def random_expression(prng: Prng, depth: int) -> str:
    """Operands joined by operators; an operand is a number, a negated operand, a parenthesised
    expression or a call."""

    def operand(depth: int) -> str:
        roll = prng.next_int(10) if depth > 0 else 0
        if roll < 5:
            return str(prng.next_int(10) if prng.next_int(4) > 0 else 10 + prng.next_int(90))
        if roll < 7:
            return "-" + operand(depth - 1)
        if roll < 9:
            return "(" + random_expression(prng, depth - 1) + ")"
        name = FUNCTIONS[prng.next_int(3)]
        count = 1 if name == "abs" else 1 + prng.next_int(3)
        return name + "(" + ", ".join(random_expression(prng, depth - 1) for _ in range(count)) + ")"

    text = operand(depth)
    for _ in range(prng.next_int(4)):
        op = "+-*^"[prng.next_int(4)]
        space = " " if prng.next_int(2) == 0 else ""
        text += space + op + space + operand(depth)
    return text


@generator("strings/pratt-parsing")
def pratt_expression(prng: Prng) -> dict:
    """A random expression of numbers, + - * ^, prefix minus, parentheses and calls, kept small enough to evaluate in 32 bits."""
    while True:
        source = random_expression(prng, 2)
        if oracle_value(source) is not None and len(source) <= 40:
            return {"expression": source}


@generator("hashing/streaming-quantiles")
def quantile_stream(prng: Prng) -> dict:
    """One to sixty values below 1000, random, sorted or with many repeats, an even k and up to three queries."""
    n = 1 + prng.next_int(60)
    shape = prng.next_int(3)
    stream = [prng.next_int(1000) if shape != 2 else 100 * prng.next_int(5) for _ in range(n)]
    if shape == 1:
        stream.sort()
    queries = [q for q in [50, 90, 99] if prng.next_int(3) > 0] or [50]
    return {"k": 2 * (2 + prng.next_int(4)), "seed": prng.next_int(1000), "random_offsets": prng.next_int(4) > 0,
            "queries": queries, "stream": stream}


@generator("hashing/heavy-hitters")
def heavy_stream(prng: Prng) -> dict:
    """One to four counters over a stream of one to thirty tool calls, often with one or two heavy ones."""
    pool = list(TOOLS)
    prng.shuffle(pool)
    pool = pool[: 2 + prng.next_int(7)]
    heavy = pool[0]
    stream = []
    for _ in range(1 + prng.next_int(30)):
        if prng.next_int(3) == 0:
            stream.append(heavy)
        else:
            stream.append(pool[prng.next_int(len(pool))])
    return {"counters": 1 + prng.next_int(4), "stream": stream}
