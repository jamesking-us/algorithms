"""Coverage-guided fuzzing: feed a program inputs made by small random changes to earlier inputs, and
watch which branches each run reaches. An input that reaches a branch no earlier input reached is kept
in the corpus and mutated further, so the fuzzer climbs through nested checks one at a time instead of
having to guess them all at once. The target is a stand-in for a parser: a chain of checks on the bytes
of its input, with a bug behind the last one."""

from algoviz import Prng, TracedGrid, TracedText, Tracer

SHOWN = 5  # how many runs are shown in full before the trace skips to the ones that find something


def checks_passed(data: str, checks: list[dict]) -> int:
    """The program under test. Each check compares some bytes of the input with a constant and is
    only reached if the one before it passed. Return how many passed; all of them means the bug."""
    passed = 0
    for check in checks:
        at = check["at"]
        if data[at:at + len(check["text"])] != check["text"]:
            break
        passed += 1
    return passed


def mutate(trial: TracedText, alphabet: str, dictionary: list[str], prng: Prng) -> None:
    """Change the input in one place: one byte to a random value or, if there is a dictionary, half
    of the time a whole dictionary word written over the bytes at a random position."""
    if dictionary and prng.next_int(2) == 1:
        word = dictionary[prng.next_int(len(dictionary))]
        at = prng.next_int(trial.size() - len(word) + 1)
        trial.splice(at, len(word), word)
    else:
        at = prng.next_int(trial.size())
        value = alphabet[prng.next_int(len(alphabet))]
        trial.set(at, value)
    trial.mark(at, "active")


def show_in_corpus(kept: TracedGrid, data: str, checks: list[dict], execution: int, passed: int) -> None:
    """Add an input to the table of the corpus: its bytes, with those that pass a check marked, and
    the run that made it."""
    row = kept.add_row(str(kept.rows() + 1))
    for i in range(len(data)):
        kept.set_text(row, i, data[i])
    kept.set(row, len(data), execution)
    for check in checks[:passed]:
        for i in range(check["at"], check["at"] + len(check["text"])):
            kept.mark(row, i, "done")


def fuzz(first: str, checks: list[dict], alphabet: str, dictionary: list[str], guided: bool, budget: int,
         prng: Prng, trial: TracedText, coverage: TracedGrid, kept: TracedGrid, t: Tracer) -> tuple[int, int, list[str]]:
    """Run the program on up to `budget` mutated inputs, stopping at the bug. Return the number of
    runs made, the deepest check passed, and the corpus. Without guidance the corpus never grows."""
    size = len(first)
    corpus = [first]
    deepest = checks_passed(first, checks)
    show_in_corpus(kept, first, checks, 0, deepest)
    for branch in range(deepest + 1):
        coverage.set(0, branch, 0)
        coverage.mark(0, branch, "done")
    for execution in range(1, budget + 1):
        if deepest == len(checks):
            return execution - 1, deepest, corpus
        skipping = execution > SHOWN
        if execution == SHOWN + 1:
            t.note("Most runs reach nothing new and are thrown away. From here on only the runs that reach a "
                   "new branch are shown")
        if skipping:
            t.pause()
        parent = corpus[prng.next_int(len(corpus))]
        trial.splice(0, size, parent)
        mutate(trial, alphabet, dictionary, prng)
        child = trial.to_string()
        passed = checks_passed(child, checks)
        t.set("checks this run passed", passed)
        if passed > deepest:  # this run reached a branch that no run before it did
            if skipping:
                t.resume()
                trial.splice(0, size, child)  # show what the skipped steps arrived at
                t.set("checks this run passed", passed)
            t.set("runs", execution)
            for branch in range(deepest + 1, passed + 1):
                coverage.set(0, branch, execution)
                coverage.mark(0, branch, "done")
            deepest = passed
            if guided:
                corpus.append(child)
                show_in_corpus(kept, child, checks, execution, passed)
        t.resume()
    t.set("runs", budget)
    return budget, deepest, corpus


def describe(check: dict) -> str:
    """A check as a column heading: "[0]=c" for one byte, "[1..3]=afe" for several."""
    at = check["at"]
    text = check["text"]
    if len(text) == 1:
        return f"[{at}]={text}"
    return f"[{at}..{at + len(text) - 1}]={text}"


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Check passed")
    t.legend("active", "Mutated")
    first = input["first_input"]
    checks = input["checks"]
    guided = input["guided"]
    budget = input["budget"]
    trial = t.text("input", first)
    coverage = t.table("coverage", ["first reached by run"], ["start"] + [describe(check) for check in checks])
    kept = t.table("corpus", [], [f"byte {i}" for i in range(len(first))] + ["made by run"])
    runs, deepest, corpus = fuzz(first, checks, input["alphabet"], input["dictionary"], guided, budget,
                                 Prng(input["seed"]), trial, coverage, kept, t)
    if deepest == len(checks):
        t.note(f"Run {runs} passes every check and reaches the bug. The corpus holds {len(corpus)} "
               f"input{'s' if len(corpus) > 1 else ''}")
    elif not guided:
        t.note(f"{budget} runs, and check {deepest + 1} never passed. Without coverage feedback every run starts "
               "again from the first input, so a byte that was right is never kept")
    elif len(checks[deepest]["text"]) > 1:
        t.note(f"{budget} runs, and check {deepest + 1} never passed. It compares {len(checks[deepest]['text'])} "
               "bytes at once: getting one of them right reaches no new branch, so nothing is kept to build on")
    else:
        t.note(f"The budget of {budget} runs is spent before check {deepest + 1} passed")
