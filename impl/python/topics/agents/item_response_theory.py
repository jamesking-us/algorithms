"""Item response theory, one-parameter (Rasch) model: every system has an ability and every task a
difficulty, on one scale, and the chance that a system passes a task is sigmoid(ability - difficulty).
Fit both sets of numbers to a pass/fail matrix by gradient ascent on the log likelihood, then sort the
matrix by them. A system is judged by which tasks it passed, not only by how many, so systems that ran
different tasks can be compared. The matrix is invented; the fit is real."""

from algoviz import TracedGrid, TracedPlot, Tracer, fmath

NOT_RUN = -1  # a cell of the matrix for a task the system was not given
RATE = 0.2
EPOCHS = 400
LIMIT = 5.0  # abilities and difficulties are kept within -LIMIT..LIMIT
SHOWN = [1, 2, 5, 10, 20, 50, 100, 200, 400]  # the epochs after which the table is brought up to date
SURPRISE = 0.8  # a result is surprising when the model gave it less than 1 - SURPRISE


def decimal(value: float) -> str:
    """The number to two decimal places, written the same way in every language."""
    hundredths = int(abs(value) * 100.0 + 0.5)
    text = str(hundredths // 100) + "." + str(hundredths % 100 // 10) + str(hundredths % 10)
    return "-" + text if value < 0.0 and hundredths > 0 else text


def clamp(value: float) -> float:
    if value > LIMIT:
        return LIMIT
    if value < -LIMIT:
        return -LIMIT
    return value


def log_likelihood(results: list[list[int]], ability: list[float], difficulty: list[float]) -> float:
    """The log of the probability the model gives to the whole matrix: the sum, over every result, of
    the log of the probability it gave to what happened."""
    total = 0.0
    for s in range(len(ability)):
        for k in range(len(difficulty)):
            if results[s][k] == NOT_RUN:
                continue
            z = ability[s] - difficulty[k]
            margin = z if results[s][k] == 1 else -z
            total -= fmath.log(1.0 + fmath.exp(-margin))
    return total


def step(results: list[list[int]], ability: list[float], difficulty: list[float]) -> None:
    """One step of gradient ascent. The slope of the log likelihood in an ability is the system's
    passes minus the passes the model expected of it; in a difficulty it is the same for the task with
    the sign turned round."""
    slope_ability = [0.0] * len(ability)
    slope_difficulty = [0.0] * len(difficulty)
    for s in range(len(ability)):
        for k in range(len(difficulty)):
            if results[s][k] == NOT_RUN:
                continue
            error = results[s][k] - fmath.sigmoid(ability[s] - difficulty[k])
            slope_ability[s] += error
            slope_difficulty[k] -= error
    for s in range(len(ability)):
        ability[s] = clamp(ability[s] + RATE * slope_ability[s])
    for k in range(len(difficulty)):
        difficulty[k] = clamp(difficulty[k] + RATE * slope_difficulty[k])


def fit(results: list[list[int]], table: TracedGrid, chart: TracedPlot, t: Tracer) -> tuple[list[float], list[float]]:
    """Fit abilities and difficulties, both starting at zero. Return them."""
    systems = len(results)
    tasks = len(results[0])
    ability = [0.0] * systems
    difficulty = [0.0] * tasks
    chart.add("log likelihood", 0, log_likelihood(results, ability, difficulty))
    shown = 0
    for epoch in range(1, EPOCHS + 1):
        step(results, ability, difficulty)
        if epoch <= 10 or epoch % 20 == 0:
            chart.add("log likelihood", epoch, log_likelihood(results, ability, difficulty))
        if shown < len(SHOWN) and epoch == SHOWN[shown]:
            shown += 1
            t.set("epoch", epoch)
            for s in range(systems):
                table.set_real(s, tasks + 1, rounded(ability[s]))
            for k in range(tasks):
                table.set_real(systems, k, rounded(difficulty[k]))
    return ability, difficulty


def rounded(value: float) -> float:
    """The value to two decimal places, for a cell."""
    hundredths = int(abs(value) * 100.0 + 0.5)
    return -hundredths / 100.0 if value < 0.0 else hundredths / 100.0


def misfit(results: list[list[int]], ability: list[float], difficulty: list[float], k: int) -> float:
    """How badly task k fits: the squared surprises of its results, divided by what the model expects
    them to add up to. About 1 is what the model predicts; well above it means the task's results go
    against the order the other tasks agree on."""
    surprise = 0.0
    expected = 0.0
    for s in range(len(ability)):
        if results[s][k] == NOT_RUN:
            continue
        p = fmath.sigmoid(ability[s] - difficulty[k])
        surprise += (results[s][k] - p) * (results[s][k] - p)
        expected += p * (1.0 - p)
    return surprise / expected if expected > 0.0 else 0.0


def descending(values: list[float]) -> list[int]:
    """Positions in order of value, largest first; of two equal ones the earlier position first."""
    order: list[int] = []
    for i in range(len(values)):
        place = len(order)
        while place > 0 and values[order[place - 1]] < values[i]:
            place -= 1
        order.insert(place, i)
    return order


def read_matrix(rows: list[str]) -> list[list[int]]:
    """'1' is a pass, '0' a fail and '.' a task the system was not given."""
    return [[1 if ch == "1" else 0 if ch == "0" else NOT_RUN for ch in row] for row in rows]


def cells(results: list[list[int]], system_order: list[int], task_order: list[int]) -> list[list[int | None]]:
    """The matrix as table rows in the given order, with a spare column for the abilities and a spare
    row for the difficulties."""
    rows: list[list[int | None]] = []
    for s in system_order:
        row: list[int | None] = [None if results[s][k] == NOT_RUN else results[s][k] for k in task_order]
        rows.append(row + [None, None])
    rows.append([None] * (len(task_order) + 2))
    return rows


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Pass")
    t.legend("target", "Surprising result")
    t.legend("frontier", "Stopped at the limit")
    t.legend("pivot", "Fits badly")
    names = input["systems"]
    results = read_matrix(input["matrix"])
    systems = len(results)
    tasks = len(results[0])
    task_names = [f"t{k + 1}" for k in range(tasks)]
    table = t.grid("results", {"values": cells(results, list(range(systems)), list(range(tasks))),
                               "row_labels": names + ["difficulty"], "col_labels": task_names + ["passed", "ability"]})
    passed = [0] * systems
    given = [0] * systems
    for s in range(systems):
        for k in range(tasks):
            if results[s][k] != NOT_RUN:
                given[s] += 1
                passed[s] += results[s][k]
        table.set_text(s, tasks, f"{passed[s]}/{given[s]}")
    chart = t.plot("log likelihood", ["log likelihood"], "epoch", "log likelihood")
    ability, difficulty = fit(results, table, chart, t)

    # The same matrix, strongest system at the top and easiest task on the left.
    system_order = descending(ability)
    task_order = descending([-d for d in difficulty])
    ordered = t.grid("sorted", {"values": cells(results, system_order, task_order) + [[None] * (tasks + 2)],
                                "row_labels": [names[s] for s in system_order] + ["difficulty", "misfit"],
                                "col_labels": [task_names[k] for k in task_order] + ["passed", "ability"]})
    stopped: list[str] = []
    for r in range(systems):
        s = system_order[r]
        ordered.set_text(r, tasks, f"{passed[s]}/{given[s]}")
        ordered.set_real(r, tasks + 1, rounded(ability[s]))
        if ability[s] >= LIMIT or ability[s] <= -LIMIT:
            ordered.mark(r, tasks + 1, "frontier")
            stopped.append(names[s])
        for c in range(tasks):
            k = task_order[c]
            if results[s][k] == NOT_RUN:
                continue
            p = fmath.sigmoid(ability[s] - difficulty[k])
            if (results[s][k] == 1 and p < 1.0 - SURPRISE) or (results[s][k] == 0 and p > SURPRISE):
                ordered.mark(r, c, "target")
            elif results[s][k] == 1:
                ordered.mark(r, c, "done")
    worst = -1  # the column of the task that fits worst
    worst_fit = 0.0
    for c in range(tasks):
        k = task_order[c]
        ordered.set_real(systems, c, rounded(difficulty[k]))
        if difficulty[k] >= LIMIT or difficulty[k] <= -LIMIT:
            ordered.mark(systems, c, "frontier")
            stopped.append(task_names[k])
        fit_k = misfit(results, ability, difficulty, k)
        ordered.set_real(systems + 1, c, rounded(fit_k))
        if fit_k > worst_fit:
            worst = c
            worst_fit = fit_k
    t.set("log likelihood", rounded(log_likelihood(results, ability, difficulty)))
    if len(stopped) > 0:
        t.note(f"No finite value fits {', '.join(stopped)}: every result there is the same, so the likelihood "
               f"keeps rising as the estimate runs off, and the fit stops it at the limit of {decimal(LIMIT)}")
    if worst_fit > 2.0:
        ordered.mark(systems + 1, worst, "pivot")
        t.note(f"{task_names[task_order[worst]]} fits badly (misfit {decimal(worst_fit)}): its passes and fails run against "
               f"the order the other tasks agree on, which is what a wrong answer key or a broken grader looks like")
    # Two systems with the same raw score that the model ranks furthest apart.
    first = -1
    second = -1
    gap = 0.5
    for a in range(systems):
        for b in range(systems):
            if passed[a] == passed[b] and given[a] == given[b] and ability[a] - ability[b] > gap:
                first = a
                second = b
                gap = ability[a] - ability[b]
    if first >= 0:
        t.note(f"{names[first]} and {names[second]} both passed {passed[first]} of {given[first]} tasks, but "
               f"{names[first]} was given harder ones: ability {decimal(ability[first])} against "
               f"{decimal(ability[second])}")
