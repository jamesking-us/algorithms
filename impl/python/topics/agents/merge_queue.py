"""Merge queue: branches written side by side by different agents are merged into main one at a time.
The queue takes the branch at its head, rebases it on the current main (a conflict if it changes a
line that main changed after the branch was cut), runs the tests on the rebased result, and merges
it or sends it back. The agents and the test suite are stand-ins: a branch is a list of line ranges,
and its test outcome is given by the input."""

from algoviz import TracedGrid, TracedList, TracedQueue, Tracer

BASE, TRIES, STATE = 0, 1, 2  # the columns of the branches table


def merge_queue(main: TracedGrid, board: TracedGrid, queue: TracedQueue, merged: TracedList, t: Tracer, files: list[str],
                changes: list[list[list[int]]], tests: list[str], breaks_with: list[int], resubmit: bool) -> tuple[list[int], list[str]]:
    """Process the queue until it is empty. Branches are numbered from 1; changes[b - 1] lists what
    branch b changes as [file, first line, last line], lines counted from 1. tests[b - 1] is "pass" or
    "fail" for the branch on its own, and breaks_with[b - 1] names a branch whose presence on main
    makes this branch's tests fail the first time (0 for none). A branch that is sent back returns
    to the end of the queue once if `resubmit` is set. Return the branches in the order they were
    merged, and the final state of every branch: "main" or "out"."""
    n = len(changes)
    version = 0  # the number of merges main has had
    merged_at = [0] * (n + 1)  # the version of main each branch made, 0 while it is not merged
    base = [0] * (n + 1)  # the version of main each branch was cut from
    tries = [0] * (n + 1)
    state = ["wait"] * n
    runs = 0
    t.set("main version", version)
    for b in range(1, n + 1):
        queue.push(b)
        board.set(b - 1, BASE, 0)
        board.set_text(b - 1, STATE, "wait")
    while not queue.empty():
        b = queue.pop()
        tries[b] += 1
        board.set(b - 1, TRIES, tries[b])
        board.mark(b - 1, STATE, "active")
        # Rebase on main: every line the branch changes must be as it was when the branch was cut.
        clash = 0
        for file, lo, hi in changes[b - 1]:
            line = lo
            while line <= hi and clash == 0:
                owner = main.get(file, line - 1)
                if owner != 0 and merged_at[owner] > base[b]:
                    clash = owner
                    t.note(f"Merge conflict: B{b} changes line {line} of {files[file]}, "
                           f"which B{owner} changed on main after B{b} was cut")
                line += 1
            if clash != 0:
                break
        passed = False
        if clash == 0:  # the quality gate: the tests run on the branch as rebased, not as written
            runs += 1
            t.set("test runs", runs)
            other = breaks_with[b - 1]
            if tests[b - 1] != "pass":
                t.note(f"The tests of B{b} fail")
            elif other != 0 and merged_at[other] > 0 and tries[b] == 1:
                t.note(f"B{b} passed its tests on its own, but on top of B{other} they fail: "
                       "only testing the rebased result shows it")
            else:
                passed = True
        if passed:
            version += 1
            merged_at[b] = version
            for file, lo, hi in changes[b - 1]:
                for line in range(lo, hi + 1):
                    main.set(file, line - 1, b)
            merged.append(b)
            t.set("main version", version)
            state[b - 1] = "main"
            board.set_text(b - 1, STATE, "main")
            board.mark(b - 1, STATE, "done")
        elif resubmit and tries[b] == 1:  # back to its agent, which redoes the work on today's main
            base[b] = version
            board.set(b - 1, BASE, version)
            board.set_text(b - 1, STATE, "back")
            board.mark(b - 1, STATE, "frontier")
            queue.push(b)
        else:
            state[b - 1] = "out"
            board.set_text(b - 1, STATE, "out")
            board.mark(b - 1, STATE, "rejected")
    return merged.to_list(), state


def describe(b: int, changes: list[list[int]], files: list[str]) -> str:
    """A branch and what it changes, as a row heading: "B2: api.py 4-7"."""
    return f"B{b}: " + ", ".join(f"{files[file]} {lo}-{hi}" for file, lo, hi in changes)


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "At the head of the queue")
    t.legend("done", "Merged")
    t.legend("frontier", "Sent back")
    t.legend("rejected", "Dropped")
    files = input["files"]
    branches = input["branches"]
    n = len(branches)
    main = t.table("main", files, [str(line) for line in range(1, input["lines"] + 1)])
    board = t.table("branches", [describe(b + 1, branches[b]["changes"], files) for b in range(n)], ["base", "tries", "state"])
    queue = t.queue("queue")
    merged = t.list("merged")
    order, _ = merge_queue(main, board, queue, merged, t, files, [branch["changes"] for branch in branches],
                           [branch["tests"] for branch in branches], [branch["breaks_with"] for branch in branches],
                           input["resubmit"])
    t.note(f"{len(order)} of {n} branches are on main, after {sum(board.value(b, TRIES) for b in range(n))} turns at the head of the queue")
