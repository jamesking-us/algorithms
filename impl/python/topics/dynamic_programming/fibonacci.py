"""Fibonacci three ways: plain recursion, recursion with a memo, and a table filled bottom-up."""

from algoviz import TracedArray, Tracer

UNKNOWN = -1  # a memo slot whose answer has not been computed yet


def fib_naive(n: int, calls: TracedArray, t: Tracer) -> int:
    """Follow the definition directly. Nothing is remembered, so subproblems are solved repeatedly."""
    t.enter("fib", n=n)
    calls.set(n, calls.to_list()[n] + 1)  # tally how often each subproblem is solved
    if n < 2:
        result = n
    else:
        a = fib_naive(n - 1, calls, t)
        b = fib_naive(n - 2, calls, t)
        result = a + b
    t.exit()
    return result


def fib_memo(n: int, memo: TracedArray, t: Tracer) -> int:
    """The same recursion, but each answer is written in the memo and looked up from then on."""
    t.enter("fib_memo", n=n)
    result = memo.get(n)
    if result == UNKNOWN:
        if n < 2:
            result = n
        else:
            a = fib_memo(n - 1, memo, t)
            b = fib_memo(n - 2, memo, t)
            result = a + b
        memo.set(n, result)
    t.exit()
    return result


def fib_table(n: int, t: Tracer) -> int:
    """No recursion: fill the table from the smallest subproblems upwards."""
    table = t.array("table", [0] * (n + 1))
    table.set(0, 0)
    if n >= 1:
        table.set(1, 1)
    for i in range(2, n + 1):
        a = table.get(i - 1)
        b = table.get(i - 2)
        table.set(i, a + b)
    answer = table.get(n)
    table.mark(n, "path")
    return answer


def run(input: dict, t: Tracer) -> None:
    n = input["n"]
    calls = t.array("calls", [0] * (n + 1))
    fib_naive(n, calls, t)
    t.note("Plain recursion is done. Next: the same recursion, but every answer is kept in a memo.")
    memo = t.array("memo", [UNKNOWN] * (n + 1))
    fib_memo(n, memo, t)
    t.note("Last: no recursion at all. Fill a table from the smallest subproblem up.")
    answer = fib_table(n, t)
    t.set("answer", answer)
