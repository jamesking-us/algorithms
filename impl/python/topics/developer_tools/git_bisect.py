"""Bisecting a commit history: a test passed on an old commit and fails on the newest one, so some commit
in between broke it. Binary search finds it: test the commit in the middle of the range still in doubt,
and whichever way it goes, half of the range is settled. Commits that cannot be tested are skipped, and
the answer is then a range. The test is a stand-in: a rule that fails from the breaking commit on."""

from algoviz import TracedGrid, Tracer

VERDICT, ORDER = 0, 1  # the rows of the history: what the test said, and which test it was


def run_test(commit: int, first_bad: int, untestable: list[int], flaky: list[int]) -> str:
    """Stand-in for checking out a commit and running the test: "pass", "fail", or "skip" when the
    commit does not build. On a commit listed as flaky the test gives the wrong verdict."""
    if commit in untestable:
        return "skip"
    broken = commit >= first_bad
    if commit in flaky:
        broken = not broken
    return "fail" if broken else "pass"


def pick(good: int, bad: int, skipped: list[bool]) -> int:
    """The commit to test next: the one nearest the middle of the range that has not been skipped,
    or -1 if every commit strictly between `good` and `bad` has been."""
    middle = (good + bad) // 2
    for step in range(bad - good):
        for commit in (middle - step, middle + step):
            if good < commit < bad and not skipped[commit]:
                return commit
    return -1


def bisect(history: TracedGrid, commits: int, first_bad: int, untestable: list[int], flaky: list[int],
           t: Tracer) -> tuple[int, int, int]:
    """Search between commit 0, known to be good, and the last commit, known to be bad. Return
    (good, bad, tests run): the first bad commit is one of good + 1 .. bad."""
    good = 0
    bad = commits - 1
    skipped = [False] * commits
    tests = 0
    history.set_text(VERDICT, good, "pass")
    history.mark(VERDICT, good, "done")
    history.set_text(VERDICT, bad, "fail")
    history.mark(VERDICT, bad, "path")
    t.set("in doubt", bad - good)
    while True:
        commit = pick(good, bad, skipped)
        if commit == -1:
            break
        history.mark(VERDICT, commit, "active")
        verdict = run_test(commit, first_bad, untestable, flaky)
        tests += 1
        t.set("tests run", tests)
        history.set(ORDER, commit, tests)
        history.set_text(VERDICT, commit, verdict)
        if verdict == "skip":
            skipped[commit] = True
            history.mark(VERDICT, commit, "visited")
        elif verdict == "pass":  # everything up to here is good
            for c in range(good + 1, commit + 1):
                history.mark(VERDICT, c, "done")
            good = commit
        else:  # everything from here on is bad
            for c in range(commit, bad):
                history.mark(VERDICT, c, "path")
            bad = commit
        t.set("in doubt", bad - good)
    return good, bad, tests


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Good")
    t.legend("path", "Bad")
    t.legend("active", "Being tested")
    t.legend("visited", "Cannot be tested")
    t.legend("target", "First bad commit")
    t.legend("pivot", "The commit that really broke it")
    commits = input["commits"]
    first_bad = input["first_bad"]
    history = t.table("history", ["verdict", "test number"], [f"c{c + 1}" for c in range(commits)])
    good, bad, tests = bisect(history, commits, first_bad, input["untestable"], input["flaky"], t)
    for c in range(good + 1, bad + 1):
        history.mark(VERDICT, c, "target")
    if bad - good > 1:
        t.note(f"The first bad commit is one of c{good + 2} to c{bad + 1}. The others in that range cannot be "
               f"tested, so {tests} tests narrow the search to {bad - good} commits and no further")
    elif bad == first_bad:
        t.note(f"c{bad + 1} is the first bad commit, found with {tests} tests. Testing the commits one at a "
               f"time from c2 would have taken {first_bad}")
    else:
        history.mark(VERDICT, first_bad, "pivot")
        t.note(f"The search reports c{bad + 1}, but the change that broke the test is in c{first_bad + 1}. "
               "One wrong verdict threw away the half that held it, and no later test looks there again")
