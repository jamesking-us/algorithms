"""The power of two choices: balls (requests) are placed in bins (servers) one at a time. Placing each
ball in a random bin leaves some bins far fuller than average. Looking at two random bins and taking
the less loaded one brings the fullest bin down to near the average, almost as well as always taking
the least loaded bin of all, which needs to know every load. When the loads a dispatcher sees are
stale, refreshed only every few balls, "least loaded" sends a whole batch to the same bin, while two
random choices spread it."""

from algoviz import Prng, TracedArray, Tracer

STRATEGIES = ["random", "two choices", "least loaded"]


def least(loads: list[int]) -> int:
    """The bin with the smallest load; the first such bin on a tie."""
    best = 0
    for b in range(1, len(loads)):
        if loads[b] < loads[best]:
            best = b
    return best


def balance(input: dict, t: Tracer) -> list[list[int]]:
    """Place the balls by all three strategies at once. Returns each strategy's final loads."""
    bins = input["bins"]
    balls = input["balls"]
    stale = input["stale"]  # loads are seen as they were at the last refresh, every `stale` balls; 1 is fresh
    prng = Prng(input["seed"])
    t.legend("target", "Fullest bin")
    labels = [str(b) for b in range(bins)]
    arrays: list[TracedArray] = [t.labelled_array(name, [0] * bins, labels) for name in STRATEGIES]
    chart = t.plot("fullest bin", STRATEGIES, "balls placed", "balls in the fullest bin", steps=STRATEGIES)
    chart.reference("average at the end", balls / bins)
    loads = [[0] * bins for _ in STRATEGIES]
    seen = [[0] * bins for _ in STRATEGIES]  # the loads as the dispatcher last saw them
    fullest = [0, 0, 0]
    top = [-1, -1, -1]  # a bin holding that many, marked
    for name in STRATEGIES:
        chart.add(name, 0, 0)
    for ball in range(balls):
        if ball % stale == 0:
            if ball == stale and stale > 1:
                t.note(f"The loads are refreshed. Until now least loaded sent every ball to bin {least(seen[2])}: "
                       f"on loads up to {stale} balls old it looked the emptiest every time")
            for s in range(len(STRATEGIES)):
                seen[s] = list(loads[s])
        first = prng.next_int(bins)
        second = prng.next_int(bins - 1)
        if second >= first:
            second += 1  # two different bins
        arrays[1].pointer("first", first)
        arrays[1].pointer("second", second)
        other = prng.next_int(bins)
        chosen = [
            other,
            first if seen[1][first] <= seen[1][second] else second,
            least(seen[2]),
        ]
        for s in range(len(STRATEGIES)):
            b = chosen[s]
            loads[s][b] += 1
            arrays[s].set(b, loads[s][b])
            if loads[s][b] > fullest[s]:
                fullest[s] = loads[s][b]
                chart.add(STRATEGIES[s], ball + 1, fullest[s])
                if top[s] != b:
                    if top[s] >= 0:
                        arrays[s].mark(top[s], "idle")
                    arrays[s].mark(b, "target")
                    top[s] = b
    arrays[1].pointer("first", -1)
    arrays[1].pointer("second", -1)
    for s, name in enumerate(STRATEGIES):
        chart.add(name, balls, fullest[s])
    t.note(f"{balls} balls in {bins} bins. Fullest bin: random {fullest[0]}, two choices {fullest[1]}, "
           f"least loaded {fullest[2]}")
    return loads


def run(input: dict, t: Tracer) -> None:
    balance(input, t)
