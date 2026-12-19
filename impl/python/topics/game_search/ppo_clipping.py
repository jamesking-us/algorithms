"""PPO's clipped objective on a three-armed bandit. A policy (a softmax over one preference per arm) collects a
batch of pulls; each pull's advantage is its reward minus the batch's average. Then several epochs of gradient
ascent reuse that one batch. Every step weighs a pull by the probability ratio new policy / old policy, which
starts at 1 and drifts as the policy changes. Without clipping nothing stops the drift: a lucky batch can push
the policy onto one arm so hard that it never tries the others again. The clipped objective takes the smaller of
ratio * advantage and clip(ratio, 1 - epsilon, 1 + epsilon) * advantage, so once a pull's ratio has left the band
in the direction its advantage favours, that pull stops pushing.

The bandit's rewards are scripted (a mean per arm plus Gaussian noise from the shared generator); the policy,
the ratios and the updates are the real computation."""

from algoviz import Prng, TracedGrid, TracedPlot, Tracer, fmath

MEAN, TAKEN, ADVANTAGE, OLD, NEW, RATIO = 0, 1, 2, 3, 4, 5  # the columns of the batch table


def softmax(preferences: list[float]) -> list[float]:
    """Probabilities proportional to exp(preference). The largest is subtracted first so exp cannot overflow."""
    top = preferences[0]
    for value in preferences:
        if value > top:
            top = value
    weights = [fmath.exp(value - top) for value in preferences]
    total = 0.0
    for weight in weights:
        total += weight
    return [weight / total for weight in weights]


def sample(probabilities: list[float], u: float) -> int:
    """The arm whose slice of [0, 1) contains u, the slices being as wide as the probabilities."""
    edge = 0.0
    for arm in range(len(probabilities) - 1):
        edge += probabilities[arm]
        if u < edge:
            return arm
    return len(probabilities) - 1


def decimal(value: float) -> str:
    """The number to two decimal places without trailing zeros, written the same way in every language."""
    hundredths = int(abs(value) * 100.0 + 0.5)
    text = str(hundredths // 100)
    if hundredths % 100 != 0:
        text += "." + str(hundredths % 100 // 10)
        if hundredths % 10 != 0:
            text += str(hundredths % 10)
    return "-" + text if value < 0.0 and hundredths > 0 else text


def expected_return(policy: list[float], means: list[float]) -> float:
    """The average reward the policy would earn: known here because the bandit is scripted."""
    total = 0.0
    for arm in range(len(policy)):
        total += policy[arm] * means[arm]
    return total


class Learner:
    """One training run. `epsilon` None means the plain, unclipped surrogate objective."""

    def __init__(self, means: list[float], noise: float, epsilon: float | None, rate: float, prng: Prng) -> None:
        self.means = means
        self.noise = noise
        self.epsilon = epsilon
        self.rate = rate
        self.prng = prng
        self.preference = [0.0] * len(means)

    def collect(self, size: int) -> tuple[list[int], list[float]]:
        """Pull `size` arms from the current policy. Returns the arms and their advantages."""
        policy = softmax(self.preference)
        arms: list[int] = []
        rewards: list[float] = []
        for _ in range(size):
            arm = sample(policy, self.prng.next_double())
            arms.append(arm)
            rewards.append(self.means[arm] + self.noise * self.prng.next_gaussian())
        average = 0.0
        for reward in rewards:
            average += reward
        average /= size
        return arms, [reward - average for reward in rewards]

    def epoch(self, arms: list[int], advantages: list[float], old: list[float]) -> None:
        """One step of gradient ascent on the surrogate objective over the whole batch."""
        policy = softmax(self.preference)
        gradient = [0.0] * len(policy)
        for i in range(len(arms)):
            arm, advantage = arms[i], advantages[i]
            ratio = policy[arm] / old[arm]
            if self.epsilon is not None:
                if advantage > 0.0 and ratio > 1.0 + self.epsilon:
                    continue  # clipped: this pull has pushed its arm up enough
                if advantage < 0.0 and ratio < 1.0 - self.epsilon:
                    continue  # clipped: this pull has pushed its arm down enough
            # d(ratio)/d preference(k) = ratio * (1 if k is the arm pulled, else 0, minus policy[k])
            for k in range(len(policy)):
                gradient[k] += advantage * ratio * ((1.0 if k == arm else 0.0) - policy[k])
        for k in range(len(policy)):
            self.preference[k] += self.rate * gradient[k] / len(arms)


def most_likely(policy: list[float]) -> int:
    """The arm the policy pulls most often; the first of them if several tie."""
    top = 0
    for arm in range(len(policy)):
        if policy[arm] > policy[top]:
            top = arm
    return top


def train(means: list[float], noise: float, epsilon: float | None, rate: float, seed: int, iterations: int,
          batch: int, epochs: int) -> list[float]:
    """A whole training run, untraced. Returns the final policy."""
    learner = Learner(means, noise, epsilon, rate, Prng(seed))
    for _ in range(iterations):
        old = softmax(learner.preference)
        arms, advantages = learner.collect(batch)
        for _ in range(epochs):
            learner.epoch(arms, advantages, old)
    return softmax(learner.preference)


def run(input: dict, t: Tracer) -> None:
    t.legend("rejected", "Outside the clip band")
    names = [a["name"] for a in input["arms"]]
    means = [float(a["mean"]) for a in input["arms"]]
    runs = input["runs"]
    iterations, batch, epochs = input["iterations"], input["batch"], input["epochs"]
    best = 0
    for arm in range(len(means)):
        if means[arm] > means[best]:
            best = arm
    returns = t.plot("return", [r["name"] for r in runs], "iteration", "expected reward")
    returns.reference("best arm", means[best])
    epsilon = runs[0]["epsilon"]  # the first run is shown in detail
    ratios = t.plot("ratio", names, "iteration", "new / old probability", log_y=True)
    if epsilon is not None:
        ratios.reference("1 + epsilon", 1.0 + epsilon)
        if epsilon < 1.0:  # a ratio cannot fall below 0, so a wider band has no lower edge
            ratios.reference("1 - epsilon", 1.0 - epsilon)
    table = t.table("batch", names, ["mean", "pulls", "advantage", "old", "new", "ratio"])
    for arm in range(len(names)):
        table.set_real(arm, MEAN, means[arm])
    learners = [Learner(means, input["noise"], r["epsilon"], input["rate"], Prng(input["seed"])) for r in runs]
    for r in range(len(runs)):
        returns.add(runs[r]["name"], 0, expected_return(softmax(learners[r].preference), means))
    for iteration in range(1, iterations + 1):
        t.set("iteration", iteration)
        for r in range(len(runs)):
            learner = learners[r]
            old = softmax(learner.preference)
            arms, advantages = learner.collect(batch)
            for _ in range(epochs):
                learner.epoch(arms, advantages, old)
            policy = softmax(learner.preference)
            if r == 0:
                for arm in range(len(names)):
                    pulls = 0
                    total = 0.0
                    for i in range(len(arms)):
                        if arms[i] == arm:
                            pulls += 1
                            total += advantages[i]
                    ratio = policy[arm] / old[arm]
                    table.set(arm, TAKEN, pulls)
                    if pulls > 0:
                        table.set_real(arm, ADVANTAGE, total / pulls)
                    else:
                        table.set_text(arm, ADVANTAGE, "-")
                    table.set_real(arm, OLD, old[arm])
                    table.set_real(arm, NEW, policy[arm])
                    table.set_real(arm, RATIO, ratio)
                    outside = epsilon is not None and (ratio > 1.0 + epsilon or ratio < 1.0 - epsilon)
                    table.mark(arm, RATIO, "rejected" if outside else "idle")
                    ratios.add(names[arm], iteration, ratio)
            returns.add(runs[r]["name"], iteration, expected_return(policy, means))
    for r in range(len(runs)):
        policy = softmax(learners[r].preference)
        top = most_likely(policy)
        t.note(f"{runs[r]['name']}: expected reward {decimal(expected_return(policy, means))} of a possible "
               f"{decimal(means[best])}; the policy pulls {names[top]} {int(policy[top] * 100.0 + 0.5)}% of the time")
    trials = input["trials"]
    summary = []
    for r in range(len(runs)):
        locked = 0
        earned = 0.0
        for seed in range(1, trials + 1):
            policy = train(means, input["noise"], runs[r]["epsilon"], input["rate"], seed, iterations, batch, epochs)
            top = most_likely(policy)
            if top != best and policy[top] >= 0.9:
                locked += 1
            earned += expected_return(policy, means)
        summary.append(f"{runs[r]['name']} ends locked onto a worse arm in {locked} and earns "
                       f"{decimal(earned / trials)} on average")
    t.note(f"Trained again with seeds 1 to {trials}: {'; '.join(summary)}")
