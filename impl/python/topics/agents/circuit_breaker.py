"""Circuit breaker: a guard in front of a tool that may be down. While closed it lets calls through and
counts failures in a row; at a threshold it opens, and calls fail at once without touching the tool;
after a cool-down it goes half-open and lets a single probe through, which closes it on success and
opens it again on failure. The tool is a stand-in: a script says in which steps it is down, and a
failed call costs a fixed timeout."""

from algoviz import Prng, TracedGrid, Tracer

CLOSED, OPEN, HALF_OPEN = 0, 1, 2  # the states of the breaker
STATE_NAMES = ["closed", "open", "half-open"]
TOOL, BREAKER, CALL, FAILURES = 0, 1, 2, 3  # the rows of the timeline


def flaky_tool(health: list[int], step: int, flake: int, prng: Prng) -> bool:
    """A stand-in for calling a remote tool: it fails in every step the script marks as down, and
    otherwise in `flake` percent of calls."""
    if health[step] == 0:
        return False
    if flake > 0 and prng.next_int(100) < flake:
        return False
    return True


class Breaker:
    def __init__(self, t: Tracer, threshold: int, cooldown: int) -> None:
        self.t = t
        self.threshold = threshold  # failures in a row that open the breaker
        self.cooldown = cooldown  # steps an open breaker waits before it lets a probe through
        self.state = CLOSED
        self.failures = 0  # failures in a row
        self.opened_at = 0
        t.set("breaker", STATE_NAMES[CLOSED])

    def allows(self, now: int) -> bool:
        """May a call go to the tool now? An open breaker turns half-open once the cool-down is over."""
        if self.state == OPEN and now - self.opened_at > self.cooldown:
            self.move(HALF_OPEN)
        return self.state != OPEN

    def record(self, succeeded: bool, now: int) -> None:
        """Take note of how a call that reached the tool ended."""
        if succeeded:
            self.failures = 0
            if self.state == HALF_OPEN:
                self.move(CLOSED)
            return
        self.failures += 1
        if self.state == HALF_OPEN or self.failures >= self.threshold:
            self.opened_at = now
            self.move(OPEN)

    def move(self, state: int) -> None:
        self.state = state
        self.t.set("breaker", STATE_NAMES[state])


def call_tool(timeline: TracedGrid, t: Tracer, breaker: Breaker | None, health: list[int], flake: int, timeout: int,
              prng: Prng) -> tuple[list[str], int, int, int]:
    """Make one call in every step. Return what happened to each ("ok", "fail", or "fast" for a call the
    breaker turned away), how many calls reached the tool, how many of those failed, and the time spent
    waiting for failures."""
    outcomes = []
    reached = 0
    failed = 0
    waited = 0
    failures = 0  # in a row, for the run without a breaker
    for step in range(len(health)):
        if breaker is not None:
            allowed = breaker.allows(step)
            timeline.set_text(BREAKER, step, "C" if breaker.state == CLOSED else "O" if breaker.state == OPEN else "H")
            if breaker.state != CLOSED:
                timeline.mark(BREAKER, step, "frontier" if breaker.state == OPEN else "active")
            if not allowed:
                outcomes.append("fast")
                timeline.set_text(CALL, step, "fast")
                timeline.mark(CALL, step, "visited")
                continue
        succeeded = flaky_tool(health, step, flake, prng)
        reached += 1
        t.set("calls that reached the tool", reached)
        if succeeded:
            failures = 0
            outcomes.append("ok")
            timeline.set_text(CALL, step, "ok")
            timeline.mark(CALL, step, "done")
        else:
            failures += 1
            failed += 1
            waited += timeout
            outcomes.append("fail")
            timeline.set_text(CALL, step, "fail")
            timeline.mark(CALL, step, "rejected")
            t.set("time spent waiting", waited)
        if breaker is not None:
            breaker.record(succeeded, step)
            failures = breaker.failures
        timeline.set(FAILURES, step, failures)
    return outcomes, reached, failed, waited


def run(input: dict, t: Tracer) -> None:
    t.legend("target", "Tool is down")
    t.legend("frontier", "Breaker open")
    t.legend("active", "Half-open: one probe")
    t.legend("done", "Served")
    t.legend("rejected", "Failed after a timeout")
    t.legend("visited", "Turned away at once")
    health = input["health"]
    steps = len(health)
    timeline = t.table("calls", ["tool up", "breaker", "call", "failures in a row"], [str(s) for s in range(steps)])
    for step in range(steps):
        timeline.set(TOOL, step, health[step])
        if health[step] == 0:
            timeline.mark(TOOL, step, "target")
    breaker = Breaker(t, input["threshold"], input["cooldown"]) if input["threshold"] > 0 else None
    t.set("calls that reached the tool", 0)
    t.set("time spent waiting", 0)
    outcomes, reached, failed, waited = call_tool(timeline, t, breaker, health, input["flake"], input["timeout"],
                                                  Prng(input["seed"]))
    if breaker is None:
        t.note(f"With no breaker all {steps} calls reached the tool: {failed} failed, each after a timeout of "
               f"{input['timeout']}, {waited} in all")
    else:
        t.note(f"The breaker turned away {steps - reached} of {steps} calls at once. {reached} reached the tool and "
               f"{failed} of those failed, costing {waited} in timeouts")
