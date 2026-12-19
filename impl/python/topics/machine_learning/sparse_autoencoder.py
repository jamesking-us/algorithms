"""Sparse autoencoder: find the features hidden in a layer's activations by learning a wider, sparser code for them.

The activations here are made the way `machine-learning/superposition` stores them: five features, rarely on
together, each written along its own fixed direction of a plane. The autoencoder sees only the 2-d points. It
has more hidden units than the plane has dimensions, f = ReLU(E·x + b), and rebuilds x' = D·f. Training
minimises the squared error plus `penalty` times the sum of the units' outputs (an L1 penalty), with every
column of D kept one unit long. With the right penalty the columns of D turn to the hidden directions.
"""

from algoviz import Prng, TracedGrid, TracedPlane, Tracer, fmath

RADIUS = 0.6  # a unit's dot is drawn this far along its direction, inside the ring of feature labels
MATCH = 0.99  # a unit within about 8 degrees of a feature's direction (cosine 0.99) has found it


def square_root(x: float) -> float:
    """Newton's method for the square root: the same steps in every language."""
    if x <= 0.0:
        return 0.0
    guess = x if x > 1.0 else 1.0
    for _ in range(80):
        better = 0.5 * (guess + x / guess)
        if better >= guess:
            break
        guess = better
    return guess


def feature_directions(angles: list[float]) -> list[list[float]]:
    """A unit vector for each angle, given in degrees."""
    directions = []
    for degrees in angles:
        turn = degrees * fmath.PI / 180.0
        directions.append([fmath.cos(turn), fmath.sin(turn)])
    return directions


def make_activations(prng: Prng, count: int, directions: list[list[float]], sparsity: float) -> list[list[float]]:
    """Each feature is off with probability `sparsity`, otherwise uniform in [0, 1); the point is their weighted sum."""
    points = []
    for _ in range(count):
        x = 0.0
        y = 0.0
        for direction in directions:
            value = prng.next_double()
            keep = prng.next_double()
            if keep >= sparsity:
                x += value * direction[0]
                y += value * direction[1]
        points.append([x, y])
    return points


class Autoencoder:
    """`units` hidden ReLU units between two numbers in and two numbers out."""

    def __init__(self, units: int, prng: Prng) -> None:
        self.decoder = []  # one direction per unit, kept one unit long
        for _ in range(units):
            x = prng.next_gaussian()
            y = prng.next_gaussian()
            length = square_root(x * x + y * y)
            self.decoder.append([x / length, y / length] if length > 0.0 else [1.0, 0.0])
        # Each unit starts by reading along the direction it writes.
        self.encoder = [[d[0], d[1]] for d in self.decoder]
        self.bias = [0.0] * units

    def encode(self, point: list[float]) -> list[float]:
        """f = ReLU(E·x + b): how strongly each unit fires on this point."""
        code = []
        for j in range(len(self.bias)):
            total = self.bias[j] + self.encoder[j][0] * point[0] + self.encoder[j][1] * point[1]
            code.append(total if total > 0.0 else 0.0)
        return code

    def decode(self, code: list[float]) -> list[float]:
        """x' = D·f: every firing unit adds its direction, scaled by how strongly it fires."""
        x = 0.0
        y = 0.0
        for j in range(len(code)):
            x += code[j] * self.decoder[j][0]
            y += code[j] * self.decoder[j][1]
        return [x, y]

    def step(self, points: list[list[float]], penalty: float, rate: float) -> None:
        """One step of gradient descent on squared error + penalty · (sum of the code), over all the points."""
        units = len(self.bias)
        encoder_slope = [[0.0, 0.0] for _ in range(units)]
        decoder_slope = [[0.0, 0.0] for _ in range(units)]
        bias_slope = [0.0] * units
        for point in points:
            code = self.encode(point)
            rebuilt = self.decode(code)
            error_x = 2.0 * (rebuilt[0] - point[0])
            error_y = 2.0 * (rebuilt[1] - point[1])
            for j in range(units):
                if code[j] > 0.0:
                    decoder_slope[j][0] += error_x * code[j]
                    decoder_slope[j][1] += error_y * code[j]
                    # The penalty pulls every firing unit down by the same amount, however strongly it fires.
                    back = error_x * self.decoder[j][0] + error_y * self.decoder[j][1] + penalty
                    encoder_slope[j][0] += back * point[0]
                    encoder_slope[j][1] += back * point[1]
                    bias_slope[j] += back
        count = len(points)
        for j in range(units):
            self.encoder[j][0] -= rate * encoder_slope[j][0] / count
            self.encoder[j][1] -= rate * encoder_slope[j][1] / count
            self.bias[j] -= rate * bias_slope[j] / count
            x = self.decoder[j][0] - rate * decoder_slope[j][0] / count
            y = self.decoder[j][1] - rate * decoder_slope[j][1] / count
            # Without this a unit could dodge the penalty by firing weakly and writing with a long direction.
            length = square_root(x * x + y * y)
            if length > 0.0:
                self.decoder[j] = [x / length, y / length]


class Measures:
    """What the autoencoder does on the points: how well it rebuilds them and how many units it uses."""

    def __init__(self, model: Autoencoder, points: list[list[float]]) -> None:
        units = len(model.bias)
        self.fired = [0] * units  # the number of points each unit fires on
        error = 0.0
        active = 0
        for point in points:
            code = model.encode(point)
            rebuilt = model.decode(code)
            error += (rebuilt[0] - point[0]) * (rebuilt[0] - point[0]) + (rebuilt[1] - point[1]) * (rebuilt[1] - point[1])
            for j in range(units):
                if code[j] > 0.0:
                    self.fired[j] += 1
                    active += 1
        self.error = error / len(points)  # mean squared distance between a point and its rebuilt copy
        self.active = active / len(points)  # mean number of units firing on a point


def nearest_feature(direction: list[float], features: list[list[float]]) -> int:
    """The feature whose direction is closest to this unit's (the largest cosine; the first one on a tie)."""
    best = 0
    for i in range(1, len(features)):
        if cosine(direction, features[i]) > cosine(direction, features[best]):
            best = i
    return best


def cosine(a: list[float], b: list[float]) -> float:
    """The cosine of the angle between two unit vectors."""
    return a[0] * b[0] + a[1] * b[1]


def percent(share: float) -> int:
    """A share as a whole percentage, rounded half away from zero."""
    scaled = share * 100.0
    return int(scaled + 0.5) if scaled >= 0.0 else -int(-scaled + 0.5)


def is_shown(epoch: int, every: int, epochs: int) -> bool:
    """Most of the movement is early: show every `every` epochs for the first ten times, then a tenth as often."""
    if epoch == epochs:
        return True
    if epoch <= 10 * every:
        return epoch % every == 0
    return epoch % (10 * every) == 0


def draw(model: Autoencoder, plane: TracedPlane, dots: list[int]) -> None:
    """Move each unit's dot to where its direction points now."""
    for j in range(len(dots)):
        plane.move(dots[j], RADIUS * model.decoder[j][0], RADIUS * model.decoder[j][1])


def report(model: Autoencoder, measures: Measures, features: list[list[float]], names: list[str], count: int,
           table: TracedGrid, plane: TracedPlane, dots: list[int]) -> tuple[int, int]:
    """Fill the table of units; return how many features were found and how many units never fire."""
    found = [False] * len(features)
    dead = 0
    for j in range(len(dots)):
        nearest = nearest_feature(model.decoder[j], features)
        closeness = cosine(model.decoder[j], features[nearest])
        table.set_text(j, 0, names[nearest])
        table.set(j, 1, percent(closeness))
        table.set(j, 2, percent(measures.fired[j] / count))
        if measures.fired[j] == 0:
            dead += 1
            table.mark(j, 2, "target")
            plane.mark(dots[j], "target")
        elif closeness >= MATCH:
            found[nearest] = True
            table.mark(j, 0, "done")
            plane.mark(dots[j], "done")
    return sum(1 for hit in found if hit), dead


def run(input: dict, t: Tracer) -> None:
    names = input["names"]
    features = feature_directions(input["angles"])
    units = input["units"]
    penalty = input["penalty"]
    prng = Prng(input["seed"])
    points = make_activations(prng, input["examples"], features, input["sparsity"])
    model = Autoencoder(units, prng)
    t.legend("done", "On a feature's direction")
    t.legend("target", "Dead unit")

    plane = t.plane("directions", input["plane"])
    for i in range(len(features)):
        plane.add(features[i][0], features[i][1], names[i], "diamond")
        plane.path(names[i], [(0.0, 0.0), (features[i][0], features[i][1])])
    dots = []
    for j in range(units):
        dots.append(plane.add(RADIUS * model.decoder[j][0], RADIUS * model.decoder[j][1], f"u{j + 1}"))
    error_chart = t.plot("error", ["error"], "epoch", "reconstruction error")
    active_chart = t.plot("active", ["active"], "epoch", "units firing per point")
    t.set("penalty", penalty)
    t.set("epoch", 0)
    measures = Measures(model, points)
    error_chart.add("error", 0, measures.error)
    active_chart.add("active", 0, measures.active)

    epochs = input["epochs"]
    every = input["every"]
    for epoch in range(1, epochs + 1):
        model.step(points, penalty, input["rate"])
        if is_shown(epoch, every, epochs):
            t.set("epoch", epoch)
            draw(model, plane, dots)
            measures = Measures(model, points)
            error_chart.add("error", epoch, measures.error)
            active_chart.add("active", epoch, measures.active)

    table = t.table("units", [f"u{j + 1}" for j in range(units)], ["nearest", "cosine %", "fires %"])
    found, dead = report(model, measures, features, names, len(points), table, plane, dots)
    t.set("features found", found)
    t.set("dead units", dead)
    if dead == units:
        t.note("Every unit is dead: none fires on any point, so every point is rebuilt as the origin")
    elif penalty == 0.0:
        t.note("With no penalty, nothing asks the code to be sparse and nothing ties a unit to one feature")
    elif found == len(features):
        t.note(f"All {found} hidden directions are found, each by a unit of its own")
    elif units < len(features):
        t.note(f"{units} units cannot give {len(features)} features a direction each. Features found: {found}; the other units sit between features or never fire")
    else:
        t.note(f"{found} of {len(features)} hidden directions are found; {dead} of {units} units are dead")
