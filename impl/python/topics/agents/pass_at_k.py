"""pass@k and pass^k: run every task of an eval several times and ask two questions of the first k
attempts. pass@k is the share of tasks where at least one of them passed; pass^k is the share where
all of them passed. As k grows the first can only climb and the second can only fall."""

from algoviz import Prng, TracedGrid, Tracer


def noisy_attempts(rates: list[int], attempts: int, prng: Prng, grid: TracedGrid) -> list[list[bool]]:
    """A stand-in for running an agent: attempt j at task i passes with probability rates[i] percent.
    Fill the grid, one row per task, and return the outcomes."""
    outcomes = []
    for task in range(len(rates)):
        row = []
        for attempt in range(attempts):
            passed = prng.next_int(100) < rates[task]
            grid.set(task, attempt, 1 if passed else 0)
            grid.mark(task, attempt, "done" if passed else "rejected")
            row.append(passed)
        outcomes.append(row)
    return outcomes


def pass_curves(grid: TracedGrid, t: Tracer) -> tuple[list[int], list[int]]:
    """For k = 1 .. the number of attempts, count the tasks with at least one pass among their first k
    attempts, and the tasks whose first k attempts all passed. Return the two lists of counts."""
    tasks = grid.rows()
    attempts = grid.cols()
    by_k = t.table("tasks counted", ["pass@k", "pass^k"], [f"k={k}" for k in range(1, attempts + 1)])
    chart = t.plot("share of tasks", ["pass@k", "pass^k"], "k", "share of tasks")
    any_passed = [False] * tasks  # so far, over attempts 1..k
    all_passed = [True] * tasks
    at_least_one = []
    every_time = []
    for k in range(1, attempts + 1):
        t.set("k", k)
        for task in range(tasks):
            passed = grid.get(task, k - 1) == 1
            any_passed[task] = any_passed[task] or passed
            all_passed[task] = all_passed[task] and passed
        some = sum(any_passed)
        every = sum(all_passed)
        by_k.set(0, k - 1, some)
        by_k.set(1, k - 1, every)
        chart.add("pass@k", k, some / tasks)
        chart.add("pass^k", k, every / tasks)
        at_least_one.append(some)
        every_time.append(every)
    return at_least_one, every_time


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Pass")
    t.legend("rejected", "Fail")
    rates = input["rates"]
    attempts = input["attempts"]
    grid = t.table("attempts", [f"task {i + 1}" for i in range(len(rates))], [str(j + 1) for j in range(attempts)])
    noisy_attempts(rates, attempts, Prng(input["seed"]), grid)
    at_least_one, every_time = pass_curves(grid, t)
    tasks = len(rates)
    t.note(f"With one attempt {at_least_one[0]} of {tasks} tasks pass. With {attempts} attempts, "
           f"{at_least_one[-1]} pass at least once (pass@{attempts}) and {every_time[-1]} pass every time (pass^{attempts})")
