"""Knowledge distillation: a small student model learns from a teacher's whole probability table, not only from its top answer.

The teacher is given: a table of scores, one per class, for every point. The student is softmax
regression. It is trained twice from the same start: once on hard labels (the teacher's top class
and nothing else) and once on the teacher's probabilities softened by a temperature.
"""

from dataclasses import dataclass, field

from algoviz import TracedGrid, TracedPlane, TracedPlot, Tracer, fmath

# The colour of group k on the plane is the colour of state COLOURS[k], so a region can match its points.
COLOURS = ["tree", "active", "done"]
LOSS, WRONG = 0, 1  # the columns of the results table


def soften(scores: list[float], temperature: float) -> list[float]:
    """The softmax of scores / temperature. A temperature above 1 moves probability from the top class to the others."""
    top = max(scores)
    p = [fmath.exp((score - top) / temperature) for score in scores]
    total = 0.0
    for value in p:
        total += value
    return [value / total for value in p]


def top_class(scores: list[float]) -> int:
    """The class with the highest score; the earliest of several equal."""
    best = 0
    for k in range(1, len(scores)):
        if scores[k] > scores[best]:
            best = k
    return best


def student_scores(weights: list[list[float]], x: float, y: float) -> list[float]:
    """Each class's score w_x·x + w_y·y + b at a position."""
    return [w[0] * x + w[1] * y + w[2] for w in weights]


def distance(weights: list[list[float]], points: list[tuple[float, float]], teacher: list[list[float]]) -> float:
    """How far the student is from the teacher on these points: the average cross-entropy between
    the teacher's probabilities and the student's, both at temperature 1."""
    total = 0.0
    for i in range(len(points)):
        z = student_scores(weights, points[i][0], points[i][1])
        top = max(z)
        spread = 0.0
        for score in z:
            spread += fmath.exp(score - top)
        log_sum = top + fmath.log(spread)
        q = soften(teacher[i], 1.0)
        for k in range(len(z)):
            total += q[k] * (log_sum - z[k])  # -q_k · log p_k, written so that it never asks for log(0)
    return total / len(points)


def clip(polygon: list[tuple[float, float]], a: float, b: float, c: float) -> list[tuple[float, float]]:
    """The part of a convex polygon where a·x + b·y + c >= 0 (one step of Sutherland-Hodgman)."""
    kept = []
    for k in range(len(polygon)):
        px, py = polygon[k]
        qx, qy = polygon[(k + 1) % len(polygon)]
        p_side = a * px + b * py + c
        q_side = a * qx + b * qy + c
        if p_side >= 0.0:
            kept.append((px, py))
        if (p_side >= 0.0) != (q_side >= 0.0):
            share = p_side / (p_side - q_side)
            kept.append((px + share * (qx - px), py + share * (qy - py)))
    return kept


def region(plane: TracedPlane, weights: list[list[float]], k: int) -> list[tuple[float, float]]:
    """Where class k scores at least as high as every other class: the plane cut by one line per rival."""
    polygon = [
        (plane.x_min(), plane.y_min()), (plane.x_max(), plane.y_min()),
        (plane.x_max(), plane.y_max()), (plane.x_min(), plane.y_max()),
    ]
    for j in range(len(weights)):
        if j != k and len(polygon) > 0:
            polygon = clip(polygon, weights[k][0] - weights[j][0], weights[k][1] - weights[j][1],
                           weights[k][2] - weights[j][2])
    return polygon if len(polygon) >= 3 else []


@dataclass
class Task:
    """What a training run needs besides its targets: the data and the step sizes."""

    points: list[tuple[float, float]] = field(default_factory=list)
    teacher: list[list[float]] = field(default_factory=list)  # the teacher's scores for each training point
    held_out: list[tuple[float, float]] = field(default_factory=list)
    held_out_teacher: list[list[float]] = field(default_factory=list)
    rate: float = 0.0
    epochs: int = 0
    every: int = 1


def train(
    name: str, targets: list[list[float]], temperature: float, task: Task,
    plane: TracedPlane, chart: TracedPlot, t: Tracer,
) -> list[list[float]]:
    """Gradient descent from all-zero weights on the cross-entropy between `targets` and the student's
    probabilities at `temperature`. Returns the weights, one row (w_x, w_y, b) per class."""
    n = len(task.points)
    classes = len(targets[0])
    weights = [[0.0, 0.0, 0.0] for _ in range(classes)]
    for epoch in range(1, task.epochs + 1):
        chart.add(name, epoch - 1, distance(weights, task.held_out, task.held_out_teacher))
        slopes = [[0.0, 0.0, 0.0] for _ in range(classes)]
        for i in range(n):
            x, y = task.points[i]
            p = soften(student_scores(weights, x, y), temperature)
            for k in range(classes):
                # Softened scores have slopes 1/T as large; the customary factor T² keeps the step size comparable.
                error = (p[k] - targets[i][k]) * temperature
                slopes[k][0] += error * x
                slopes[k][1] += error * y
                slopes[k][2] += error
        for k in range(classes):
            for m in range(3):
                weights[k][m] -= task.rate * slopes[k][m] / n
        if epoch % task.every == 0 or epoch == task.epochs:
            t.set("epoch", epoch)
            for k in range(classes):
                plane.path(name + ", class " + str(k + 1), region(plane, weights, k), closed=True, state=COLOURS[k])
    chart.add(name, task.epochs, distance(weights, task.held_out, task.held_out_teacher))
    return weights


def judge(
    row: int, weights: list[list[float]], task: Task, dots: list[int], plane: TracedPlane, results: TracedGrid,
) -> list[int]:
    """Compare a trained student with the teacher on the held-out points. Returns the dots where their top classes differ."""
    wrong = []
    for i in range(len(task.held_out)):
        z = student_scores(weights, task.held_out[i][0], task.held_out[i][1])
        if top_class(z) != top_class(task.held_out_teacher[i]):
            wrong.append(dots[i])
    if len(wrong) > 0:
        plane.mark_all(wrong, "rejected")
    results.set_real(row, LOSS, distance(weights, task.held_out, task.held_out_teacher))
    results.set(row, WRONG, len(wrong))
    return wrong


def run(input: dict, t: Tracer) -> None:
    classes = len(input["train"][0][2])
    for k in range(classes):
        t.legend(COLOURS[k], "Class " + str(k + 1))
    t.legend("rejected", "Disagrees with the teacher")
    t.legend("pivot", "Hard-label student")
    temperature = input["temperature"]
    plane = t.plane("points", input["plane"])
    task = Task()
    for x, y, scores in input["train"]:
        dot = plane.add(float(x), float(y))
        plane.group(dot, top_class(scores))
        task.points.append((float(x), float(y)))
        task.teacher.append([float(score) for score in scores])
    dots = []
    for x, y, scores in input["held_out"]:
        dot = plane.add(float(x), float(y), shape="diamond")
        plane.group(dot, top_class(scores))
        task.held_out.append((float(x), float(y)))
        task.held_out_teacher.append([float(score) for score in scores])
        dots.append(dot)
    chart = t.plot("distance from the teacher", ["hard labels", "soft targets"], "epoch", "held-out cross-entropy")
    results = t.table("results", ["hard labels", "soft targets"], ["held-out loss", "disagreements"])
    task.rate = input["learning_rate"]
    task.epochs = input["epochs"]
    task.every = input["every"]

    # Student 1: only the teacher's top class for each point, as a 1 among 0s.
    hard = [[1.0 if k == top_class(scores) else 0.0 for k in range(classes)] for scores in task.teacher]
    t.set("temperature", 1)
    weights = train("hard labels", hard, 1.0, task, plane, chart, t)
    wrong = judge(0, weights, task, dots, plane, results)
    for k in range(classes):  # this student's regions stay on screen, in one colour, to compare with the next
        plane.path("hard labels, class " + str(k + 1), region(plane, weights, k), closed=True, state="pivot")

    # Student 2: the same model from the same start, on the teacher's probabilities at the temperature.
    t.note("The same student starts again from zero, now on the teacher's softened probabilities")
    if len(wrong) > 0:
        plane.mark_all(wrong, "idle")
    soft = [soften(scores, temperature) for scores in task.teacher]
    t.set("temperature", temperature)
    weights = train("soft targets", soft, temperature, task, plane, chart, t)
    judge(1, weights, task, dots, plane, results)
