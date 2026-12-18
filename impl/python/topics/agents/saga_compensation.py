"""Saga with compensation: an action made of steps in separate systems that share no transaction. Every
step has a compensating action that undoes it. When a step fails, the steps already done are undone in
reverse order. A compensation can fail too, or succeed with its reply lost, so it is retried and must
be safe to run twice. A step with no compensation cannot be taken back, which is why such a step
belongs at the end. The systems are stand-ins: a step sets a flag, its compensation clears it, and a
script says which calls fail."""

from algoviz import TracedGrid, Tracer

STATE, EFFECT, TRIES = 0, 1, 2  # the columns of the saga's table
RESULT = 0  # the column of the log


def run_saga(saga: TracedGrid, log: TracedGrid, t: Tracer, names: list[str], undos: list[str],
             undo_fails: list[list[str]], fail_at: int, max_tries: int) -> tuple[str, list[int]]:
    """Run the steps in order; step `fail_at` fails (-1: none does). On a failure, compensate the steps
    done so far, last first. undos[s] names the compensation of step s ("" if it has none), and
    undo_fails[s] scripts its first attempts: "error" fails before doing anything, "lost" undoes the
    step but loses the reply. Return how the saga ended ("completed", "compensated" or "inconsistent")
    and, for every step, whether its effect is in the world (1) or not (0)."""
    n = len(names)
    effect = [0] * n
    done = 0
    for s in range(n):
        row = log.add_row(names[s])
        if s == fail_at:
            log.set_text(row, RESULT, "fail")
            log.mark(row, RESULT, "rejected")
            saga.set_text(s, STATE, "fail")
            saga.mark(s, STATE, "rejected")
            break
        effect[s] = 1
        done += 1
        log.set_text(row, RESULT, "ok")
        saga.set_text(s, STATE, "done")
        saga.mark(s, STATE, "done")
        saga.set(s, EFFECT, 1)
    if done == n:
        return "completed", effect
    t.note(f"\"{names[fail_at]}\" failed: there is no transaction to roll back, so the {done} "
           f"{'step' if done == 1 else 'steps'} already done must be undone one by one, last first")
    clean = True
    for s in range(done - 1, -1, -1):
        if undos[s] == "":
            clean = False
            saga.set_text(s, STATE, "kept")
            saga.mark(s, STATE, "target")
            t.note(f"\"{names[s]}\" has no compensation: its effect stays although the saga is being undone")
            continue
        tries = 0
        undone = False
        while not undone and tries < max_tries:
            tries += 1
            saga.set(s, TRIES, tries)
            row = log.add_row(f"undo: {undos[s]}")
            fate = undo_fails[s][tries - 1] if tries <= len(undo_fails[s]) else "ok"
            if fate == "error":  # the compensation did nothing
                log.set_text(row, RESULT, "fail")
                log.mark(row, RESULT, "rejected")
                continue
            if effect[s] == 1:
                effect[s] = 0
                saga.set(s, EFFECT, 0)
            if fate == "lost":  # the step is undone, but the saga was not told
                log.set_text(row, RESULT, "lost")
                log.mark(row, RESULT, "frontier")
                t.note(f"\"{undos[s]}\" worked but its reply was lost. The saga cannot tell, so it runs the "
                       "compensation again: undoing what is already undone must count as success")
                continue
            undone = True
            log.set_text(row, RESULT, "ok")
            saga.set_text(s, STATE, "undo")
            saga.mark(s, STATE, "visited")
        if not undone:
            clean = False
            saga.set_text(s, STATE, "help")
            saga.mark(s, STATE, "rejected")
            t.note(f"\"{undos[s]}\" did not succeed in {max_tries} tries: the saga stops retrying and a person "
                   "must finish the clean-up")
    return ("compensated" if clean else "inconsistent"), effect


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Done")
    t.legend("rejected", "Failed")
    t.legend("visited", "Compensated")
    t.legend("frontier", "Reply lost")
    t.legend("target", "Cannot be undone")
    steps = input["steps"]
    names = [step["name"] for step in steps]
    saga = t.table("saga", names, ["state", "effect", "undo tries"])
    log = t.table("log", [], ["result"])
    outcome, effect = run_saga(saga, log, t, names, [step["undo"] for step in steps],
                               [step["undo_fails"] for step in steps], input["fail_at"], input["max_tries"])
    left = [names[s] for s in range(len(names)) if effect[s] == 1]
    if outcome == "completed":
        t.note(f"All {len(names)} steps succeeded: the saga is complete and nothing had to be undone")
    elif outcome == "compensated":
        t.note("Every completed step has been compensated: the systems are back where they started")
    else:
        t.note("The saga failed and its clean-up is not finished. Still in effect: "
               f"{', '.join(left) if left else 'nothing, but the saga could not confirm it'}")
