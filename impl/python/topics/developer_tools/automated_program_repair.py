"""Automated program repair by generate and validate: run the tests and record which lines each one
executes, rank the lines by how much more often they run in failing tests than in passing ones, then try
small changes at the most suspicious lines (another operator, a constant moved by one) and keep the first
changed program that passes every test."""

from algoviz import TracedGrid, Tracer

WHEN, RESULT, LEFT, OP, RIGHT = 0, 1, 2, 3, 4  # the columns of the program table
SWAPS = {"<": ["<=", ">="], "<=": ["<", ">"], ">": [">=", "<="], ">=": [">", "<"], "==": ["!="], "!=": ["=="],
         "+": ["-"], "-": ["+"], "*": ["+"]}


def is_number(text: str) -> bool:
    """Constants are written as digits, perhaps with a minus sign; anything else names a variable."""
    return text[0] == "-" or text[0].isdigit()


def execute(program: list[list[str]], names: list[str], args: list[int]) -> tuple[int, list[bool]]:
    """Run the program on one input. Each line is [when, result, left, op, right]: it sets `result` to
    `left op right`, but only if `when` is empty, names a variable that is not 0, or is "!" and a
    variable that is 0. Returns the last value assigned and, for every line, whether it ran."""
    values = dict(zip(names, args))

    def value(text: str) -> int:
        return int(text) if is_number(text) else values.get(text, 0)

    last = 0
    ran = []
    for line in program:
        when = line[WHEN]
        if when != "" and (value(when[1:]) != 0 if when[0] == "!" else value(when) == 0):
            ran.append(False)
            continue
        ran.append(True)
        left, right, op = value(line[LEFT]), value(line[RIGHT]), line[OP]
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
    return last, ran


def suspiciousness(failed_here: int, failed: int, passed_here: int, passed: int) -> int:
    """The Tarantula score of a line, in percent: the share of the failing tests that run it, against
    that share plus the share of the passing tests that run it. 0 if no failing test runs the line."""
    if failed_here == 0:
        return 0
    if passed_here == 0:
        return 100
    return (100 * failed_here * passed) // (failed_here * passed + passed_here * failed)


def patches_at(line: list[str]) -> list[tuple[int, str]]:
    """Every small change to try on one line, as (column, new text): the operator replaced by each of
    its near relatives, then each constant moved up and down by one."""
    changes = [(OP, other) for other in SWAPS.get(line[OP], [])]
    for column in (LEFT, RIGHT):
        if is_number(line[column]):
            changes.append((column, str(int(line[column]) + 1)))
            changes.append((column, str(int(line[column]) - 1)))
    return changes


def first_failure(program: list[list[str]], names: list[str], tests: list[dict]) -> int:
    """The number of the first test the program fails, or -1 if it passes them all."""
    for k, test in enumerate(tests):
        if execute(program, names, test["args"])[0] != test["expect"]:
            return k
    return -1


def localise(program: list[list[str]], names: list[str], tests: list[dict], spectrum: TracedGrid) -> list[int]:
    """Run every test, record the lines it executes, and score each line. Returns the scores."""
    failed = 0
    failed_here = [0] * len(program)
    passed_here = [0] * len(program)
    for k, test in enumerate(tests):
        result, ran = execute(program, names, test["args"])
        fails = result != test["expect"]
        failed += 1 if fails else 0
        spectrum.set_text(0, k, "fail" if fails else "pass")
        spectrum.mark(0, k, "target" if fails else "done")
        for at in range(len(program)):
            if ran[at]:
                spectrum.set_text(at + 1, k, "ran")
                if fails:
                    failed_here[at] += 1
                else:
                    passed_here[at] += 1
    scores = []
    for at in range(len(program)):
        scores.append(suspiciousness(failed_here[at], failed, passed_here[at], len(tests) - failed))
        spectrum.set(at + 1, len(tests), scores[at])
    return scores


def by_suspicion(scores: list[int]) -> list[int]:
    """The lines some failing test runs, most suspicious first; equal scores keep the order of the program."""
    order = [at for at in range(len(scores)) if scores[at] > 0]
    for i in range(1, len(order)):  # insertion sort: stable, and the list is short
        j = i
        while j > 0 and scores[order[j - 1]] < scores[order[j]]:
            order[j - 1], order[j] = order[j], order[j - 1]
            j -= 1
    return order


def repair(program: list[list[str]], names: list[str], tests: list[dict], scores: list[int], code: TracedGrid,
           spectrum: TracedGrid, tried: TracedGrid, t: Tracer) -> tuple[int, int, str] | None:
    """Try the changes line by line in order of suspicion; validate each by running the tests. The first
    change that passes them all is left in the program and returned as (line, column, new text)."""
    attempts = 0
    for at in by_suspicion(scores):
        spectrum.mark(at + 1, len(tests), "pivot")
        for column, text in patches_at(program[at]):
            original = program[at][column]
            program[at][column] = text  # make the candidate
            code.set_text(at, column, text)
            code.mark(at, column, "pivot")
            attempts += 1
            row = tried.add_row(f"{attempts}: line {at + 1}, {original} to {text}")
            failed = first_failure(program, names, tests)
            last = len(tests) - 1 if failed < 0 else failed
            for k in range(last + 1):  # a run stops at the first failing test
                tried.set_text(row, k, "fail" if k == failed else "pass")
            t.set("candidates", attempts)
            if failed < 0:
                tried.set_text(row, len(tests), "keep")
                tried.mark(row, len(tests), "path")
                code.mark(at, column, "path")
                return at, column, text
            tried.set_text(row, len(tests), "drop")
            program[at][column] = original  # and put the code back
            code.set_text(at, column, original)
            code.mark(at, column, "idle")
        spectrum.mark(at + 1, len(tests), "visited")
    return None


def test_label(test: dict) -> str:
    return f"f({', '.join(str(a) for a in test['args'])}) = {test['expect']}"


def run(input: dict, t: Tracer) -> None:
    t.legend("target", "Failing")
    t.legend("done", "Passing")
    t.legend("pivot", "Being changed")
    t.legend("visited", "No fix here")
    t.legend("path", "Patch")
    program = [list(line) for line in input["program"]]
    names = input["inputs"]
    tests = input["tests"]
    held_out = input["held_out"]
    lines = [f"line {at + 1}" for at in range(len(program))]
    code = t.table("program", lines, ["when", "result", "left", "op", "right"])
    for at, line in enumerate(program):
        for column, text in enumerate(line):
            if text != "":
                code.set_text(at, column, text)
    labels = [test_label(test) for test in tests]
    spectrum = t.table("spectrum", ["verdict"] + lines, labels + ["suspicion"])
    scores = localise(program, names, tests, spectrum)
    if first_failure(program, names, tests) < 0:
        t.note(f"The program passes all {len(tests)} tests: there is nothing to repair")
        return
    t.note("Lines that failing tests run and passing tests do not are the most suspicious. "
           "Try small changes there first")
    tried = t.table("patches", [], labels + ["verdict"])
    patch = repair(program, names, tests, scores, code, spectrum, tried, t)
    if patch is None:
        t.note("No single small change passes every test: the fix is outside what this search can try")
        return
    at, column, text = patch
    t.note(f"Line {at + 1} with {input['program'][at][column]} changed to {text} passes all {len(tests)} tests")
    for test in held_out:
        result = execute(program, names, test["args"])[0]
        if result != test["expect"]:
            t.note(f"But on a test that was held back, {test_label(test)}, the patched program gives {result}: "
                   "the patch fits the tests, not the intent")
            return
    if held_out:
        count = len(held_out)
        t.note(f"It also passes the {count} {'test' if count == 1 else 'tests'} that {'was' if count == 1 else 'were'} "
               "held back")
