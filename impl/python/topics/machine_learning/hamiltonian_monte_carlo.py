"""Hamiltonian Monte Carlo: draw samples from a density by sliding across it like a frictionless puck.

The density p(q) becomes a landscape of height U(q) = -log p(q). Each step gives the puck a random push (a momentum
drawn from a normal distribution), follows its motion for L leapfrog steps of size eps, and accepts the end point
with probability exp(H_start - H_end), where H = U(q) + |momentum|^2 / 2 is the total energy. Exact motion keeps H
fixed, so almost every proposal is accepted however far it travels; the leapfrog's error decides the rest. A
random-walk Metropolis-Hastings chain runs on the same density for comparison.
"""

from algoviz import Prng, TracedPlane, Tracer, fmath


class Target:
    """-log of an unnormalised density on the plane, and its gradient."""

    def __init__(self, spec: dict) -> None:
        self.banana = spec["kind"] == "banana"
        self.rho = spec["rho"] if not self.banana else 0.0
        self.bend = spec["bend"] if self.banana else 0.0
        self.width = spec["width"] if self.banana else 1.0

    def energy(self, x: float, y: float) -> float:
        """U(x, y). A correlated normal: (x² - 2ρxy + y²) / (2(1 - ρ²)). A banana: x²/2 + (y - b(x² - 1))² / (2w²)."""
        if self.banana:
            bent = y - self.bend * (x * x - 1.0)
            return x * x / 2.0 + bent * bent / (2.0 * self.width * self.width)
        return (x * x - 2.0 * self.rho * x * y + y * y) / (2.0 * (1.0 - self.rho * self.rho))

    def gradient(self, x: float, y: float) -> list[float]:
        if self.banana:
            bent = (y - self.bend * (x * x - 1.0)) / (self.width * self.width)
            return [x - 2.0 * self.bend * x * bent, bent]
        scale = 1.0 - self.rho * self.rho
        return [(x - self.rho * y) / scale, (y - self.rho * x) / scale]

    def density(self, x: float, y: float) -> float:
        return fmath.exp(-self.energy(x, y))


def leapfrog(target: Target, x: float, y: float, px: float, py: float, eps: float,
             steps: int) -> tuple[list[tuple[float, float]], float, float]:
    """A half step of momentum, then alternating full steps of position and momentum, then a last half step.
    Returns the positions visited and the final momentum."""
    path = [(x, y)]
    slope = target.gradient(x, y)
    px -= eps / 2.0 * slope[0]
    py -= eps / 2.0 * slope[1]
    for step in range(steps):
        x += eps * px
        y += eps * py
        path.append((x, y))
        slope = target.gradient(x, y)
        if step < steps - 1:
            px -= eps * slope[0]
            py -= eps * slope[1]
    px -= eps / 2.0 * slope[0]
    py -= eps / 2.0 * slope[1]
    return path, px, py


def accepted(prng: Prng, log_ratio: float) -> bool:
    """Accept with probability min(1, exp(log_ratio)). A uniform number is drawn every time, accepted or not."""
    u = prng.next_double()
    return log_ratio >= 0.0 or u < fmath.exp(log_ratio)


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


def mean_jump(xs: list[float], ys: list[float]) -> float:
    """The average distance from one sample to the next; a rejection counts as a jump of zero."""
    total = 0.0
    for k in range(1, len(xs)):
        dx = xs[k] - xs[k - 1]
        dy = ys[k] - ys[k - 1]
        total += square_root(dx * dx + dy * dy)
    return total / (len(xs) - 1)


def lag_one(values: list[float]) -> float:
    """The correlation between each sample's x and the next one's: near 1 means the chain barely moves."""
    mean = 0.0
    for v in values:
        mean += v
    mean /= len(values)
    top = 0.0
    bottom = 0.0
    for k in range(len(values)):
        bottom += (values[k] - mean) * (values[k] - mean)
        if k > 0:
            top += (values[k] - mean) * (values[k - 1] - mean)
    return top / bottom if bottom > 0.0 else 1.0


def one_place(x: float) -> str:
    """A non-negative number as text with one decimal, the same in every language."""
    tenths = int(x * 10.0 + 0.5)
    return f"{tenths // 10}.{tenths % 10}"


def run(input: dict, t: Tracer) -> None:
    prng = Prng(input["seed"])
    target = Target(input["target"])
    eps = input["eps"]
    steps = input["steps"]
    walk = input["walk"]
    samples = input["samples"]
    t.legend("path", "Accepted trajectory")
    t.legend("rejected", "Rejected trajectory")

    plane = t.plane("target density", input["plane"])
    plane.set_field(31, 31, target.density)
    chart = t.plot("x of each sample", ["HMC", "random walk"], "sample", "x")
    hx = [input["start"][0]]
    hy = [input["start"][1]]
    wx = [input["start"][0]]
    wy = [input["start"][1]]
    hmc_points = [plane.add(hx[0], hy[0])]
    plane.group(hmc_points[0], 0)
    hmc_accepted = 0
    walk_accepted = 0
    worst = 0.0
    t.set("step size", eps)
    t.set("leapfrog steps", steps)
    for n in range(1, samples + 1):
        # HMC: a random push, a simulated slide, then accept or reject the end of the slide.
        x = hx[-1]
        y = hy[-1]
        px = prng.next_gaussian()
        py = prng.next_gaussian()
        start = target.energy(x, y) + (px * px + py * py) / 2.0
        path, px, py = leapfrog(target, x, y, px, py, eps, steps)
        end_x = path[-1][0]
        end_y = path[-1][1]
        end = target.energy(end_x, end_y) + (px * px + py * py) / 2.0
        error = end - start
        t.set("energy error", error)
        if (error if error >= 0.0 else -error) > (worst if worst >= 0.0 else -worst):
            worst = error
        if accepted(prng, start - end):
            plane.path("trajectory", path, False, "path")
            hmc_points.append(plane.add(end_x, end_y))
            plane.group(hmc_points[-1], 0)
            hx.append(end_x)
            hy.append(end_y)
            hmc_accepted += 1
        else:
            plane.path("trajectory", path, False, "rejected")
            hx.append(x)
            hy.append(y)
        chart.add("HMC", n, hx[-1])

        # Random-walk Metropolis-Hastings: a small random step, kept with probability p(new) / p(old).
        x = wx[-1]
        y = wy[-1]
        dx = prng.next_gaussian()
        dy = prng.next_gaussian()
        new_x = x + walk * dx
        new_y = y + walk * dy
        if accepted(prng, target.energy(x, y) - target.energy(new_x, new_y)):
            plane.group(plane.add(new_x, new_y, None, "diamond"), 1)
            wx.append(new_x)
            wy.append(new_y)
            walk_accepted += 1
        else:
            wx.append(x)
            wy.append(y)
        chart.add("random walk", n, wx[-1])

    table = t.table("chains", ["HMC", "random walk"], ["accepted %", "mean jump", "lag-1 correlation of x"])
    table.set(0, 0, 100 * hmc_accepted // samples)
    table.set(1, 0, 100 * walk_accepted // samples)
    hmc_jump = mean_jump(hx, hy)
    walk_jump = mean_jump(wx, wy)
    table.set_real(0, 1, hmc_jump)
    table.set_real(1, 1, walk_jump)
    table.set_real(0, 2, lag_one(hx))
    table.set_real(1, 2, lag_one(wx))
    t.set("largest energy error", worst)
    if hmc_accepted * 2 < samples:
        t.note(f"Only {hmc_accepted} of {samples} trajectories accepted: with steps this large the leapfrog does not keep the energy, the error grows, and exp(H_start - H_end) is tiny")
    elif walk_jump == 0.0:
        t.note("Every random-walk proposal was rejected: that chain never left its starting point")
    elif hmc_jump > 2.0 * walk_jump:
        t.note(f"Each HMC sample costs {steps} gradient evaluations but moves on average {one_place(hmc_jump / walk_jump)} times as far as a random-walk step")
    else:
        t.note(f"With L = {steps} the slide is too short to go anywhere: HMC moves barely further than the random walk, and its samples stay strongly correlated")
