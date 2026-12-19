"""Reflexion: an agent attempts a task, an evaluator names what went wrong, a short lesson about it is
written to a memory, and the next attempt is made with the lessons in front of it. Blind retries make
the same attempts with no memory. The loop, the memory and its limit are the real mechanism; the agent
is a stand-in that falls into each pitfall of the task with a given chance unless a lesson forbids it,
and the evaluator is code that reports the first step that went wrong."""

from algoviz import Prng, TracedGrid, TracedPlot, Tracer

RIGHT, WRONG = 0, 1  # the two ways to do a step
NO_LESSON = -1


class Memory:
    """The lessons kept between attempts, oldest first. A lesson says which way of doing one step to
    avoid. A new lesson about a step replaces the old one, and when there are more than `capacity`
    lessons (0 for no limit) the oldest is dropped."""

    def __init__(self, capacity: int) -> None:
        self.capacity = capacity
        self.steps: list[int] = []  # the step each lesson is about
        self.avoid: list[int] = []  # the way it says to avoid
        self.rows: list[int] = []  # where each lesson is shown

    def lesson_for(self, step: int) -> int:
        """Which way the memory says to avoid at this step, or NO_LESSON."""
        for k in range(len(self.steps)):
            if self.steps[k] == step:
                return self.avoid[k]
        return NO_LESSON

    def learn(self, step: int, avoid: int, row: int) -> list[int]:
        """Add a lesson. Return the rows of the lessons that had to go to make room for it."""
        dropped: list[int] = []
        for k in range(len(self.steps)):
            if self.steps[k] == step:
                dropped.append(self.rows[k])
                del self.steps[k], self.avoid[k], self.rows[k]
                break
        self.steps.append(step)
        self.avoid.append(avoid)
        self.rows.append(row)
        if self.capacity > 0 and len(self.steps) > self.capacity:
            dropped.append(self.rows[0])
            del self.steps[0], self.avoid[0], self.rows[0]
        return dropped


def scripted_attempt(pulls: list[int], memory: Memory | None, prng: Prng) -> list[int]:
    """The stand-in for the agent: at every step it takes the wrong way with the step's chance, unless a
    lesson rules one of the two ways out, in which case it takes the other."""
    choices = []
    for step in range(len(pulls)):
        tempted = prng.next_int(100) < pulls[step]
        lesson = NO_LESSON if memory is None else memory.lesson_for(step)
        if lesson == WRONG:
            choices.append(RIGHT)
        elif lesson == RIGHT:
            choices.append(WRONG)
        else:
            choices.append(WRONG if tempted else RIGHT)
    return choices


def evaluate(choices: list[int], error: int, prng: Prng) -> tuple[int, int]:
    """The evaluator: the first step done the wrong way, and the way to avoid there. With `error`
    percent chance it blames a step that was done right instead. Returns (-1, RIGHT) for a pass."""
    first = -1
    for step in range(len(choices)):
        if choices[step] == WRONG:
            first = step
            break
    if first < 0:
        return -1, RIGHT
    if error > 0 and prng.next_int(100) < error:
        innocent = [step for step in range(len(choices)) if choices[step] == RIGHT]
        if len(innocent) > 0:
            return innocent[prng.next_int(len(innocent))], RIGHT
    return first, WRONG


def episode(pulls: list[int], with_lessons: bool, capacity: int, error: int, max_attempts: int, prng: Prng) -> int:
    """One run of the loop, untraced. Return the attempt that passed, or 0 if none did."""
    memory = Memory(capacity) if with_lessons else None
    for attempt in range(1, max_attempts + 1):
        choices = scripted_attempt(pulls, memory, prng)
        step, avoid = evaluate(choices, error, prng)
        if step < 0:
            return attempt
        if memory is not None:
            memory.learn(step, avoid, 0)
    return 0


def lesson_text(names: list[str], pitfalls: list[str], step: int, avoid: int) -> str:
    if avoid == WRONG:
        return f"{names[step]}: avoid \"{pitfalls[step]}\""
    return f"{names[step]}: do it another way"


def show_episode(names: list[str], pitfalls: list[str], pulls: list[int], with_lessons: bool, capacity: int, error: int,
                 max_attempts: int, prng: Prng, t: Tracer) -> int:
    """The same loop as `episode`, shown attempt by attempt."""
    attempts = t.table("attempts", [], names)
    lessons: TracedGrid | None = t.table("lessons", [], ["attempt"]) if with_lessons else None
    memory = Memory(capacity) if with_lessons else None
    for attempt in range(1, max_attempts + 1):
        t.set("attempt", attempt)
        choices = scripted_attempt(pulls, memory, prng)
        row = attempts.add_row(f"attempt {attempt}")
        for step in range(len(names)):
            attempts.set_text(row, step, "ok" if choices[step] == RIGHT else "bad")
            attempts.mark(row, step, "done" if choices[step] == RIGHT else "target")
        step, avoid = evaluate(choices, error, prng)
        if step < 0:
            t.note(f"Attempt {attempt} passes: every step is done the right way")
            return attempt
        attempts.mark(row, step, "pivot")
        if memory is None or lessons is None:
            continue
        lesson_row = lessons.add_row(lesson_text(names, pitfalls, step, avoid))
        lessons.set(lesson_row, 0, attempt)
        if avoid == RIGHT:
            lessons.mark(lesson_row, 0, "path")
            t.note(f"The evaluator blames \"{names[step]}\", which was done right. The lesson it leaves will push "
                   f"the next attempts into the pitfall there")
        for dropped in memory.learn(step, avoid, lesson_row):
            lessons.mark(dropped, 0, "frontier")
        t.set("lessons in memory", len(memory.steps))
    t.note(f"None of the {max_attempts} attempts passes")
    return 0


def compare(pulls: list[int], capacity: int, error: int, max_attempts: int, episodes: int, prng: Prng,
            chart: TracedPlot) -> tuple[int, int]:
    """Run many episodes both ways, each pair from the same random draws, and chart the share solved
    within 1, 2, ... attempts. Return how many each way solved in the end."""
    solved_lessons = [0] * (max_attempts + 1)  # solved_lessons[k]: episodes that passed on attempt k
    solved_blind = [0] * (max_attempts + 1)
    for _ in range(episodes):
        seed = prng.next_int(1000000000)
        solved_lessons[episode(pulls, True, capacity, error, max_attempts, Prng(seed))] += 1
        solved_blind[episode(pulls, False, capacity, error, max_attempts, Prng(seed))] += 1
    within_lessons = 0
    within_blind = 0
    for k in range(1, max_attempts + 1):
        within_lessons += solved_lessons[k]
        within_blind += solved_blind[k]
        chart.add("with lessons", k, 100.0 * within_lessons / episodes)
        chart.add("blind retries", k, 100.0 * within_blind / episodes)
    return within_lessons, within_blind


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Done right")
    t.legend("target", "Pitfall")
    t.legend("pivot", "Blamed by the evaluator")
    t.legend("path", "Wrong lesson")
    t.legend("frontier", "No longer in memory")
    names = [step["name"] for step in input["steps"]]
    pitfalls = [step["pitfall"] for step in input["steps"]]
    pulls = [step["pull"] for step in input["steps"]]
    with_lessons = input["mode"] == "lessons"
    capacity = input["capacity"]
    error = input["evaluator_error"]
    max_attempts = input["max_attempts"]
    episodes = input["episodes"]
    show_episode(names, pitfalls, pulls, with_lessons, capacity, error, max_attempts, Prng(input["seed"]), t)
    chart = t.plot("solved within this many attempts", ["with lessons", "blind retries"], "attempts",
                   "percent of episodes")
    lessons, blind = compare(pulls, capacity, error, max_attempts, episodes, Prng(input["seed"]), chart)
    t.set("solved with lessons", f"{lessons} of {episodes}")
    t.set("solved by blind retries", f"{blind} of {episodes}")
    t.note(f"Over {episodes} episodes of up to {max_attempts} attempts, the loop with lessons solves {lessons} and "
           f"blind retries solve {blind}. Each pair of episodes starts from the same random draws")
