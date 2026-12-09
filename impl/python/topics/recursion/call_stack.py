"""Recursion and the call stack: two small recursive functions, watched one call at a time."""

from algoviz import TracedArray, Tracer


def factorial(n: int, results: TracedArray, t: Tracer) -> int:
    """n! is n times (n - 1)!, and 0! is 1. results[k] shows what the call for k returned."""
    t.enter("factorial", n=n)
    results.pointer("n", n)
    if n == 0:
        result = 1  # the base case: no further call
    else:
        smaller = factorial(n - 1, results, t)
        results.pointer("n", n)
        result = n * smaller  # this multiplication had to wait for the call to return
    results.set(n, result)
    t.exit()
    return result


def sum_from(values: TracedArray, i: int, sums: TracedArray, t: Tracer) -> int:
    """The sum of values[i], values[i + 1], ... to the end. sums[k] shows what the call for k returned."""
    t.enter("sum_from", i=i)
    sums.pointer("i", i)
    if i == values.size():
        result = 0  # the base case: nothing is left to add
    else:
        first = values.get(i)
        rest = sum_from(values, i + 1, sums, t)
        sums.pointer("i", i)
        result = first + rest  # this addition had to wait for the call to return
    sums.set(i, result)
    t.exit()
    return result


def run(input: dict, t: Tracer) -> None:
    if "n" in input:
        n = input["n"]
        answer = factorial(n, t.array("results", [0] * (n + 1)), t)
        t.set("factorial", answer)
    if "values" in input:
        values = t.array("values", input["values"])
        answer = sum_from(values, 0, t.array("sums", [0] * (values.size() + 1)), t)
        t.set("sum", answer)
