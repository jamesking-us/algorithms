"""Learning from preferences. A labeller is shown two answers at a time and says which is better. A reward
model gives every answer a score r and is fitted by gradient ascent on the Bradley-Terry likelihood, in which
answer w beats answer l with probability sigmoid(r_w - r_l). Direct preference optimisation (DPO) skips the
reward model: it moves a policy, here a softmax over the same answers, so that the preferred answer of each
pair gains probability relative to a frozen reference policy; beta sets how far from the reference it may go.

The labeller is scripted: each answer has a hidden quality, and a comparison prefers the answer whose quality
(plus, for a biased labeller, a bonus per word of length) is higher after Gaussian noise from the shared
generator. The fitting and the DPO updates are the real computations, on five answers."""

from algoviz import Prng, TracedGrid, TracedPlot, Tracer, fmath

QUALITY, LENGTH, REWARD, REFERENCE = 0, 1, 2, 3  # the first columns of the answers table; one policy column per beta


def decimal(value: float) -> str:
    """The number to two decimal places without trailing zeros, written the same way in every language."""
    hundredths = int(abs(value) * 100.0 + 0.5)
    text = str(hundredths // 100)
    if hundredths % 100 != 0:
        text += "." + str(hundredths % 100 // 10)
        if hundredths % 10 != 0:
            text += str(hundredths % 10)
    return "-" + text if value < 0.0 and hundredths > 0 else text


def softmax(logits: list[float]) -> list[float]:
    """Probabilities proportional to exp(logit). The largest is subtracted first so exp cannot overflow."""
    top = logits[0]
    for value in logits:
        if value > top:
            top = value
    weights = [fmath.exp(value - top) for value in logits]
    total = 0.0
    for weight in weights:
        total += weight
    return [weight / total for weight in weights]


def order_by(scores: list[float]) -> list[int]:
    """The answers from the highest score to the lowest; equal scores keep their order."""
    order: list[int] = []
    for i in range(len(scores)):
        k = len(order)
        while k > 0 and scores[order[k - 1]] < scores[i]:
            k -= 1
        order.insert(k, i)
    return order


def label(prng: Prng, quality: list[float], length: list[int], noise: float, length_bias: float) -> tuple[int, int]:
    """The scripted labeller: pick two different answers and return (preferred, other)."""
    n = len(quality)
    i = prng.next_int(n)
    j = prng.next_int(n - 1)
    if j >= i:
        j += 1
    gap = (quality[i] + length_bias * length[i]) - (quality[j] + length_bias * length[j])
    gap += noise * prng.next_gaussian()
    return (i, j) if gap > 0.0 else (j, i)


def fit_rewards(pairs: list[tuple[int, int]], n: int, epochs: int, rate: float, chart: TracedPlot,
                names: list[str], every: int) -> list[float]:
    """Gradient ascent on the mean log-likelihood of the preferences under the Bradley-Terry model."""
    reward = [0.0] * n
    for epoch in range(1, epochs + 1):
        gradient = [0.0] * n
        for winner, loser in pairs:
            push = 1.0 - fmath.sigmoid(reward[winner] - reward[loser])  # how surprised the model still is
            gradient[winner] += push
            gradient[loser] -= push
        for k in range(n):
            reward[k] += rate * gradient[k] / len(pairs)
        if epoch % every == 0 or epoch == 1:
            for k in range(n):
                chart.add(names[k], epoch, reward[k])
    return reward


def train_dpo(pairs: list[tuple[int, int]], reference: list[float], beta: float, epochs: int, rate: float,
              table: TracedGrid, column: int) -> list[float]:
    """DPO on a softmax policy over the answers, starting from the reference. For a pair (w, l) the margin is
    beta times how much more the policy favours w over l than the reference does; the loss is -log sigmoid(margin).
    The table shows the policy after epochs 1, 2, 4, 8 and so on: a small beta needs many more epochs."""
    n = len(reference)
    logits = list(reference)
    shown = 1  # the next epoch after which the table is brought up to date
    for epoch in range(1, epochs + 1):
        gradient = [0.0] * n
        for winner, loser in pairs:
            margin = beta * ((logits[winner] - logits[loser]) - (reference[winner] - reference[loser]))
            push = beta * (1.0 - fmath.sigmoid(margin))
            gradient[winner] += push
            gradient[loser] -= push
        for k in range(n):
            logits[k] += rate * gradient[k] / len(pairs)
        if epoch == shown or epoch == epochs:
            policy = softmax(logits)
            for k in range(n):
                table.set_real(k, column, policy[k])
            shown *= 2
    return softmax(logits)


def percent(p: float) -> int:
    """A probability as a whole number of percent, rounded to the nearest."""
    return int(p * 100.0 + 0.5)


def ranking(order: list[int], names: list[str]) -> str:
    return " > ".join(names[k] for k in order)


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Ranked as truly")
    t.legend("rejected", "Ranked out of place")
    answers = input["answers"]
    n = len(answers)
    names = [a["name"] for a in answers]
    quality = [float(a["quality"]) for a in answers]
    length = [a["length"] for a in answers]
    betas = input["betas"]
    prng = Prng(input["seed"])
    wins = t.table("wins", names, names)
    columns = ["quality", "length", "reward", "reference"] + [f"policy beta={decimal(b)}" for b in betas]
    table = t.table("answers", [f"{a['name']}: {a['text']}" for a in answers], columns)
    reference = [float(x) for x in input["reference"]]
    start = softmax(reference)
    for k in range(n):
        table.set_real(k, QUALITY, quality[k])
        table.set(k, LENGTH, length[k])
        table.set_real(k, REFERENCE, start[k])
    counts = [[0] * n for _ in range(n)]
    pairs: list[tuple[int, int]] = []
    for _ in range(input["comparisons"]):
        winner, loser = label(prng, quality, length, input["noise"], input["length_bias"])
        pairs.append((winner, loser))
        counts[winner][loser] += 1
        wins.set(winner, loser, counts[winner][loser])
    chart = t.plot("reward model", names, "epoch", "reward")
    every = input["show_every"]
    reward = fit_rewards(pairs, n, input["epochs"], input["rate"], chart, names, every)
    learned = order_by(reward)
    truth = order_by(quality)
    for place in range(n):
        table.set_real(learned[place], REWARD, reward[learned[place]])
        table.mark(learned[place], REWARD, "done" if learned[place] == truth[place] else "rejected")
    verdict = "the same order" if learned == truth else "a different order"
    t.note(f"Rewards rank the answers {ranking(learned, names)}; their hidden quality ranks them "
           f"{ranking(truth, names)}: {verdict}")
    for b in range(len(betas)):
        beta = betas[b]
        policy = train_dpo(pairs, reference, beta, input["dpo_epochs"], input["dpo_rate"], table, REFERENCE + 1 + b)
        # The policy DPO aims at, if the reward model is right: the reference reweighted by exp(reward / beta).
        target = softmax([reference[k] + reward[k] / beta for k in range(n)])
        top = order_by(policy)[0]
        t.note(f"DPO with beta = {decimal(beta)}: the policy gives {names[top]} {percent(policy[top])}% "
               f"(the reference gave {percent(start[top])}%). Reweighting the reference by exp(reward / beta) "
               f"predicts {percent(target[top])}%")
