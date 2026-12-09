"""Linear congruential generator: pseudo-random numbers from one multiplication, one addition and one remainder."""

from algoviz import Tracer


def next_state(state: int, multiplier: int, increment: int, modulus: int) -> int:
    """The whole generator: each number is computed from the one before it and from nothing else."""
    return (multiplier * state + increment) % modulus


def generate(
    multiplier: int, increment: int, modulus: int, seed: int, count: int, t: Tracer
) -> tuple[int, int] | None:
    """Generate `count` numbers after the seed, watching for the first one that comes back.

    Return (lead, period): how many numbers come before the cycle and how long the cycle is,
    or None if no number came back. The seed must be below the modulus, and the modulus below 2^31."""
    sequence = t.array("sequence", [seed] + [0] * count)
    first_seen = [-1] * modulus  # first_seen[x]: the position where x first appeared
    first_seen[seed] = 0
    lead, period = 0, 0  # the period stays 0 until a number comes back
    state = seed
    for i in range(1, count + 1):
        state = next_state(state, multiplier, increment, modulus)
        sequence.set(i, state)
        if period > 0:
            sequence.range("repeat", lead + period, i)
        elif first_seen[state] < 0:
            first_seen[state] = i
            sequence.range("generated", 0, i)
        else:
            # The same number again. The next one depends only on this one, so everything repeats.
            lead = first_seen[state]
            period = i - lead
            sequence.mark(lead, "active")
            sequence.mark(i, "active")
            sequence.range("generated", 0, -1)
            if lead > 0:
                sequence.range("lead-in", 0, lead - 1)
            sequence.range("cycle", lead, i - 1)
            sequence.range("repeat", i, i)
            t.set("period", period)
    return (lead, period) if period > 0 else None


def run(input: dict, t: Tracer) -> None:
    generate(input["multiplier"], input["increment"], input["modulus"], input["seed"], input["count"], t)
