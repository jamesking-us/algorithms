"""Big integer arithmetic: add and multiply numbers of any length, one decimal digit at a time, carrying as on paper."""

from algoviz import TracedGrid, Tracer

CARRY, ADDEND_X, ADDEND_Y, SUM = range(4)  # the rows of the addition table
FACTOR_X, FACTOR_Y, PRODUCT = range(3)  # the rows of the multiplication table


def digit_table(rows: list[str], numbers: list[str], width: int, t: Tracer) -> TracedGrid:
    """A table with a column for each decimal place, the units on the right. The column headed k is worth 10^k.

    numbers[r] fills row r, written from the right; the other rows start blank."""
    values = []
    for r in range(len(rows)):
        number = numbers[r] if r < len(numbers) else ""
        values.append([None] * (width - len(number)) + [int(c) for c in number])
    places = [str(k) for k in range(width - 1, -1, -1)]
    return t.grid("digits", {"values": values, "row_labels": rows, "col_labels": places})


def add(x: str, y: str, t: Tracer) -> str:
    """Return x + y. Both are strings of decimal digits."""
    width = max(len(x), len(y)) + 1  # one more place for a final carry
    digits = digit_table(["carry", "x", "y", "x + y"], ["", x, y], width, t)
    carry = 0
    for k in range(width - 1):  # place k, from the units up; its column is width - 1 - k
        column = width - 1 - k
        total = carry
        if k < len(x):
            total += digits.get(ADDEND_X, column)
        if k < len(y):
            total += digits.get(ADDEND_Y, column)
        digits.set(SUM, column, total % 10)
        carry = total // 10  # at most 9 + 9 + 1 = 19, so the carry is 0 or 1
        if carry > 0:
            digits.set(CARRY, column - 1, carry)  # written above the next place, as on paper
    if carry > 0:
        digits.set(SUM, 0, carry)
    return read_row(digits, SUM)


def multiply(x: str, y: str, t: Tracer) -> str:
    """Return x × y by long multiplication: each digit of y times all of x, added into the product at its place."""
    m, n = len(x), len(y)
    width = m + n  # a product of an m-digit and an n-digit number has at most m + n digits
    digits = digit_table(["x", "y", "x × y"], [x, y], width, t)
    for j in range(n):  # digit j of y, from the units up
        digits.mark(FACTOR_Y, width - 1 - j, "active")
        multiplier = digits.get(FACTOR_Y, width - 1 - j)
        carry = 0
        for i in range(m):  # digit i of x times digit j of y belongs at place i + j
            column = width - 1 - (i + j)
            digit = digits.get(FACTOR_X, width - 1 - i)
            current = digits.get(PRODUCT, column)
            total = current + digit * multiplier + carry  # at most 9 + 81 + 9 = 99
            digits.set(PRODUCT, column, total % 10)
            carry = total // 10
            t.set("carry", carry)
        digits.set(PRODUCT, width - 1 - (j + m), carry)  # place j + m has not been written yet: no addition needed
        digits.mark(FACTOR_Y, width - 1 - j, "idle")
    t.set("carry", None)
    return read_row(digits, PRODUCT)


def read_row(digits: TracedGrid, row: int) -> str:
    """The number in a row of the table, without leading zeros or blanks."""
    text = "".join(str(digits.value(row, c)) for c in range(digits.cols())).lstrip("0")
    return text if text else "0"


def run(input: dict, t: Tracer) -> None:
    x, y = input["x"], input["y"]
    if input["operation"] == "add":
        result = add(x, y, t)
        t.note(f"{x} + {y} = {result}")
    else:
        result = multiply(x, y, t)
        t.note(f"{x} × {y} = {result}")
