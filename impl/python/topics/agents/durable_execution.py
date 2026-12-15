"""Durable execution: a workflow writes the result of every step to a log before it moves on. When the
process crashes and starts again, the workflow runs from the top, but a step whose result is in the
log is not run again: its logged result is used, so its side effect happens once. Beside it, the
same workflow with no log, which repeats everything after a crash. The steps are stand-ins: each
only counts how often it really ran, and returns a number that differs from run to run."""

from algoviz import TracedGrid, Tracer

RUNS, RESULT, UNDONE = 0, 1, 2  # the columns of a workflow's table
LOGGED = 0  # the column of the log


def run_workflow(t: Tracer, names: list[str], table: TracedGrid, log: TracedGrid | None, crashes: list[list],
                 rewind_after: int, rewind_to: int) -> tuple[list[int], list[int], list[int]]:
    """Run the steps in order until all are done, restarting from the top after every crash. With a
    log, a step that is in it is replayed, not run. crashes lists the crash points in the order they
    strike: [s, "before"] just before step s really runs, [s, "after"] after its side effect but
    before its result is logged. With a log, once step rewind_after is first logged the workflow is
    rewound to the checkpoint after the first rewind_to steps (-1 for no rewind). Return how often
    each step really ran, how often it was undone, and the results of the last run."""
    n = len(names)
    runs = [0] * n
    undone = [0] * n
    results = [0] * n
    entries = 0  # steps whose results are in the log
    next_crash = 0
    rewound = False
    starts = 0
    while True:
        starts += 1
        t.set("process starts", starts)
        crashed = False
        s = 0
        while s < n and not crashed:
            if log is not None and s < entries:  # replay: take the logged result, do nothing
                results[s] = log.get(s, LOGGED)
                table.set(s, RESULT, results[s])
                table.mark(s, RESULT, "visited")
                s += 1
                continue
            if next_crash < len(crashes) and crashes[next_crash] == [s, "before"]:
                next_crash += 1
                crashed = True
                continue
            runs[s] += 1  # the side effect happens in the world
            table.set(s, RUNS, runs[s])
            if runs[s] - undone[s] > 1:
                table.mark(s, RUNS, "rejected")
            results[s] = 100 * (s + 1) + runs[s]
            table.set(s, RESULT, results[s])
            if next_crash < len(crashes) and crashes[next_crash] == [s, "after"]:
                next_crash += 1
                crashed = True
                continue
            if log is not None:  # the checkpoint: the result is safe before the next step starts
                if entries == log.rows():
                    log.add_row(names[s])
                log.set(entries, LOGGED, results[s])
                log.mark(entries, LOGGED, "done")
                entries += 1
                if s == rewind_after and not rewound:
                    rewound = True
                    t.note(f"Rewind to the checkpoint after {names[rewind_to - 1] if rewind_to > 0 else 'the start'}: "
                           "the later steps are undone, newest first, and their log records dropped")
                    for k in range(entries - 1, rewind_to - 1, -1):
                        undone[k] += 1
                        results[k] = 0
                        table.set(k, UNDONE, undone[k])
                        table.clear(k, RESULT)
                        log.clear(k, LOGGED)
                        log.mark(k, LOGGED, "idle")
                    entries = rewind_to
                    s = rewind_to
                    continue
            s += 1
        if not crashed:
            return runs, undone, results
        if log is None:
            t.note("Crash: the process dies and its memory is lost. Nothing records what was done, so the restart begins again")
        elif entries == 0:
            t.note("Crash: the process dies and its memory is lost. The log is empty, so the restart begins again")
        else:
            t.note(f"Crash: the process dies and its memory is lost. The log survives: the restart replays {entries} "
                   f"{'step' if entries == 1 else 'steps'} from it")
        for k in range(n):  # the results held in memory are gone
            if results[k] != 0:
                results[k] = 0
                table.clear(k, RESULT)
                table.mark(k, RESULT, "idle")


def repeated(names: list[str], runs: list[int], undone: list[int]) -> str:
    """The names of the steps whose side effect happened more than once without being undone."""
    found = [names[s] for s in range(len(names)) if runs[s] - undone[s] > 1]
    return ", ".join(found)


def run(input: dict, t: Tracer) -> None:
    t.legend("visited", "Replayed from the log")
    t.legend("done", "Logged")
    t.legend("rejected", "Side effect repeated")
    names = input["steps"]
    crashes = input["crashes"]
    plain = t.table("without log", names, ["runs", "result"])
    runs, undone, _ = run_workflow(t, names, plain, None, crashes, -1, 0)
    twice = repeated(names, runs, undone)
    if twice != "":
        t.note(f"Without a log, the restart repeated the side effects of: {twice}")
    rewind_after = input["rewind_after"]
    durable = t.table("with log", names, ["runs", "result", "undone"] if rewind_after >= 0 else ["runs", "result"])
    log = t.table("log", [], ["result"])
    runs, undone, _ = run_workflow(t, names, durable, log, crashes, rewind_after, input["rewind_to"])
    twice = repeated(names, runs, undone)
    if twice != "":
        t.note(f"Even with the log, this ran twice: {twice}. The crash fell between its side effect and its log "
               "record, so the step must be safe to repeat")
    elif rewind_after < 0:
        t.note("With the log, every side effect happened exactly once")
