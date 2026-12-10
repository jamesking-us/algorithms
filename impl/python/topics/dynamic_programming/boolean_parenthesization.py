"""Boolean parenthesization: in how many ways can brackets be put into T|F&T^F so that it comes out true?

Two tables over the stretches of the expression: the ways each stretch can be true, and false.
"""

from algoviz import TracedText, Tracer


def count_true(expression: TracedText, t: Tracer) -> int:
    """`expression` alternates operands (T, F) and operators (& | ^), starting and ending with an operand."""
    n = (expression.size() + 1) // 2  # operand k is at position 2k, the operator after it at 2k + 1
    names = [f"{expression.peek(2 * k)}{k + 1}" for k in range(n)]
    when_true = t.table("true", names, names)  # true[i][j]: the ways operands i..j can be bracketed to give T
    when_false = t.table("false", names, names)  # false[i][j]: the same for F

    for i in range(n):
        if expression.get(2 * i) == "T":
            when_true.set(i, i, 1)
            when_false.set(i, i, 0)
        else:
            when_true.set(i, i, 0)
            when_false.set(i, i, 1)

    for length in range(2, n + 1):
        for i in range(n - length + 1):
            j = i + length - 1
            expression.range("stretch", 2 * i, 2 * j)
            ways_true, ways_false = 0, 0
            for k in range(i, j):
                # The operator after operand k is applied last: to i..k on its left and k+1..j on its right.
                op = expression.get(2 * k + 1)
                left_true = when_true.get(i, k)
                left_false = when_false.get(i, k)
                right_true = when_true.get(k + 1, j)
                right_false = when_false.get(k + 1, j)
                both = (left_true + left_false) * (right_true + right_false)  # every pairing of the two sides
                if op == "&":
                    ways_true += left_true * right_true
                    ways_false += both - left_true * right_true
                elif op == "|":
                    ways_true += both - left_false * right_false
                    ways_false += left_false * right_false
                else:  # "^"
                    ways_true += left_true * right_false + left_false * right_true
                    ways_false += left_true * right_true + left_false * right_false
            when_true.set(i, j, ways_true)
            when_false.set(i, j, ways_false)
    expression.range("stretch", 1, 0)
    when_true.mark(0, n - 1, "done")
    t.set("ways to get true", when_true.value(0, n - 1))
    return when_true.value(0, n - 1)


def run(input: dict, t: Tracer) -> None:
    count_true(t.text("expression", input["expression"]), t)
