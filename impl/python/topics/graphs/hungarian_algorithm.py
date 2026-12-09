"""Hungarian algorithm: give each worker one job at the least total cost, by reducing a cost table until enough zeros line up."""

from algoviz import TracedGrid, Tracer


def reduce_rows(table: TracedGrid) -> None:
    """Take each row's smallest entry away from the whole row."""
    n = table.rows()
    for r in range(n):
        smallest = table.get(r, 0)
        for c in range(1, n):
            value = table.get(r, c)
            smallest = min(smallest, value)
        if smallest > 0:
            for c in range(n):
                table.set(r, c, table.value(r, c) - smallest)


def reduce_columns(table: TracedGrid) -> None:
    """Take each column's smallest entry away from the whole column."""
    n = table.rows()
    for c in range(n):
        smallest = table.get(0, c)
        for r in range(1, n):
            value = table.get(r, c)
            smallest = min(smallest, value)
        if smallest > 0:
            for r in range(n):
                table.set(r, c, table.value(r, c) - smallest)


def match_zeros(table: TracedGrid) -> tuple[list[int], list[int]]:
    """As many zeros as possible with no two in the same row or column: a largest matching of rows to columns.

    Returns the column matched to each row and the row matched to each column, -1 where there is none.
    Each row in turn looks for a free column, moving earlier rows to other zeros if it must.
    """
    n = table.rows()
    col_of = [-1] * n
    row_of = [-1] * n

    def place(r: int, tried: list[bool]) -> bool:
        for c in range(n):
            if table.value(r, c) == 0 and not tried[c]:
                tried[c] = True
                if row_of[c] == -1 or place(row_of[c], tried):
                    col_of[r] = c
                    row_of[c] = r
                    return True
        return False

    for r in range(n):
        place(r, [False] * n)
    return col_of, row_of


def cover_zeros(table: TracedGrid, col_of: list[int], row_of: list[int]) -> tuple[list[bool], list[bool]]:
    """The fewest lines through rows and columns that cover every zero (König's construction).

    Start from the rows without a matched zero. From a reached row, every zero leads to its
    column; from a reached column, its matched zero leads back to a row. The lines are the
    rows not reached and the columns reached: one line through each matched zero.
    """
    n = table.rows()
    reached_row = [col_of[r] == -1 for r in range(n)]
    reached_col = [False] * n
    work = [r for r in range(n) if reached_row[r]]
    for r in work:  # the list grows while it is being read
        for c in range(n):
            if table.value(r, c) == 0 and not reached_col[c]:
                reached_col[c] = True
                back = row_of[c]  # never -1: a free column here would extend the matching
                reached_row[back] = True
                work.append(back)
    return [not reached for reached in reached_row], reached_col


def assign(costs: TracedGrid, table: TracedGrid, t: Tracer) -> tuple[list[int], int]:
    """Return the job given to each worker in a cheapest assignment, and its total cost.

    `costs` holds what each worker (row) charges for each job (column). `table` starts as a
    copy of it and is reduced in place: an assignment that is cheapest for one is cheapest for the other.
    """
    n = table.rows()
    reduce_rows(table)
    reduce_columns(table)

    while True:
        col_of, row_of = match_zeros(table)
        matched = 0
        for r in range(n):
            if col_of[r] != -1:
                table.mark(r, col_of[r], "frontier")
                matched += 1
        t.set("independent zeros", matched)
        if matched == n:
            break

        covered_row, covered_col = cover_zeros(table, col_of, row_of)
        t.note(f"{matched} lines cover every zero, fewer than {n}: the zeros cannot yet give everyone a job")
        for r in range(n):
            for c in range(n):
                if (covered_row[r] or covered_col[c]) and col_of[r] != c:
                    table.mark(r, c, "rejected")

        smallest = -1
        smallest_r, smallest_c = 0, 0
        for r in range(n):
            for c in range(n):
                if not covered_row[r] and not covered_col[c]:
                    value = table.get(r, c)
                    if smallest == -1 or value < smallest:
                        smallest, smallest_r, smallest_c = value, r, c
        table.mark(smallest_r, smallest_c, "pivot")
        t.set("smallest uncovered", smallest)

        # Take it from every uncovered entry and give it to every entry under two lines.
        for r in range(n):
            for c in range(n):
                if not covered_row[r] and not covered_col[c]:
                    table.set(r, c, table.value(r, c) - smallest)
                elif covered_row[r] and covered_col[c]:
                    table.set(r, c, table.value(r, c) + smallest)
        for r in range(n):
            for c in range(n):
                if covered_row[r] or covered_col[c] or (r == smallest_r and c == smallest_c):
                    table.mark(r, c, "idle")

    total = 0
    for r in range(n):
        table.mark(r, col_of[r], "done")
        costs.mark(r, col_of[r], "done")
        total += costs.get(r, col_of[r])
    t.set("total cost", total)
    return col_of, total


def run(input: dict, t: Tracer) -> None:
    costs = t.grid("costs", input["costs"])
    table = t.grid("reduced", input["costs"])
    assign(costs, table, t)
