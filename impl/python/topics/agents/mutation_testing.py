"""Mutation testing: to find out how good a test suite is, break the code on purpose and see whether the
tests notice. Each mutant is the function with one small change: one operator swapped or one constant
moved by one. A mutant is killed if some test fails on it, and survives if every test still passes; the
share of mutants killed is the mutation score."""

from algoviz import TracedGrid, Tracer

RESULT, LEFT, OP, RIGHT, ELSE = 0, 1, 2, 3, 4  # the columns of the program table
SWAPS = {"<": ["<=", ">="], "<=": ["<", ">"], ">": [">=", "<="], ">=": [">", "<"], "==": ["!="], "!=": ["=="],
         "+": ["-"], "-": ["+"], "*": ["+"]}


def is_number(text: str) -> bool:
    """Constants are written as digits, perhaps with a minus sign; anything else names a variable."""
    return text[0] == "-" or text[0].isdigit()


def evaluate(program: list[list[str]], names: list[str], args: list[int]) -> int:
    """Run the program on one input. Each line is [result, left, op, right] or, for a choice,
    [result, condition, "?", if true, if false]. The value of the last line is returned."""
    values = dict(zip(names, args))

    def value(text: str) -> int:
        return int(text) if is_number(text) else values[text]

    last = 0
    for line in program:
        left = value(line[LEFT])
        op = line[OP]
        if op == "?":
            last = value(line[RIGHT]) if left != 0 else value(line[ELSE])
        else:
            right = value(line[RIGHT])
            if op == "+":
                last = left + right
            elif op == "-":
                last = left - right
            elif op == "*":
                last = left * right
            elif op == "<":
                last = 1 if left < right else 0
            elif op == "<=":
                last = 1 if left <= right else 0
            elif op == ">":
                last = 1 if left > right else 0
            elif op == ">=":
                last = 1 if left >= right else 0
            elif op == "==":
                last = 1 if left == right else 0
            else:
                last = 1 if left != right else 0
        values[line[RESULT]] = last
    return last


def mutations(program: list[list[str]]) -> list[tuple[int, int, str]]:
    """Every single change to try, as (line, column, new text): each operator replaced by its near
    relatives, and each constant moved up and down by one."""
    changes = []
    for at, line in enumerate(program):
        for other in SWAPS.get(line[OP], []):
            changes.append((at, OP, other))
        for column in range(LEFT, len(line)):
            if column != OP and is_number(line[column]):
                changes.append((at, column, str(int(line[column]) + 1)))
                changes.append((at, column, str(int(line[column]) - 1)))
    return changes


def first_failure(program: list[list[str]], names: list[str], tests: list[dict]) -> int:
    """The number of the first test the program fails, or -1 if it passes them all."""
    for k, test in enumerate(tests):
        if evaluate(program, names, test["args"]) != test["expect"]:
            return k
    return -1


def mutation_score(program: list[list[str]], names: list[str], tests: list[dict], code: TracedGrid,
                   results: TracedGrid, t: Tracer) -> tuple[int, int]:
    """Run the suite on every mutant. Return how many were killed and how many there were."""
    killed = 0
    changes = mutations(program)
    for number, (at, column, text) in enumerate(changes):
        original = program[at][column]
        program[at][column] = text  # make the mutant
        code.set_text(at, column, text)
        code.mark(at, column, "pivot")
        row = results.add_row(f"{number + 1}: line {at + 1}, {original} to {text}")
        failed = first_failure(program, names, tests)
        last = len(tests) - 1 if failed < 0 else failed
        for k in range(last + 1):  # a run stops at the first failing test
            results.set_text(row, k, "fail" if k == failed else "pass")
        if failed >= 0:
            killed += 1
            results.set_text(row, len(tests), "dead")
            results.mark(row, len(tests), "done")
        else:
            results.set_text(row, len(tests), "live")
            results.mark(row, len(tests), "rejected")
        program[at][column] = original  # and put the code back
        code.set_text(at, column, original)
        code.mark(at, column, "idle")
        t.set("killed", f"{killed} of {number + 1}")
    return killed, len(changes)


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Killed")
    t.legend("rejected", "Survived")
    t.legend("pivot", "Mutated")
    program = input["program"]
    names = input["inputs"]
    tests = input["tests"]
    code = t.table("program", [str(at + 1) for at in range(len(program))], ["result", "left", "op", "right", "else"])
    for at, line in enumerate(program):
        for column, text in enumerate(line):
            code.set_text(at, column, text)
    labels = [f"f({', '.join(str(a) for a in test['args'])}) = {test['expect']}" for test in tests]
    results = t.table("mutants", [], labels + ["verdict"])
    failed = first_failure(program, names, tests)
    if failed >= 0:
        t.note(f"The unchanged program fails test {failed + 1} ({labels[failed]}): "
               "the suite must pass before mutants mean anything")
        return
    t.note(f"The unchanged program passes all {len(tests)} tests. Now change it, one small thing at a time")
    killed, total = mutation_score(program, names, tests, code, results, t)
    if total == 0:
        t.note("There is nothing to mutate in this program")
    elif killed == total:
        t.note(f"All {total} mutants are killed: every small change to the code makes some test fail")
    else:
        alive = total - killed
        t.note(f"Mutation score {killed} of {total}: {alive} {'mutant survives' if alive == 1 else 'mutants survive'}, "
               f"so the tests would not notice {'that change' if alive == 1 else 'those changes'} to the code")
