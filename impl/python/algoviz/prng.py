"""SplitMix64, as specified in spec/trace-v1.md.

Every language's tracer library implements exactly this generator so that randomized
algorithms make the same choices everywhere.
"""

MASK64 = (1 << 64) - 1


class Prng:
    def __init__(self, seed: int) -> None:
        self._state = seed & MASK64

    def next_u64(self) -> int:
        self._state = (self._state + 0x9E3779B97F4A7C15) & MASK64
        z = self._state
        z = ((z ^ (z >> 30)) * 0xBF58476D1CE4E5B9) & MASK64
        z = ((z ^ (z >> 27)) * 0x94D049BB133111EB) & MASK64
        return z ^ (z >> 31)

    def next_int(self, bound: int) -> int:
        """Uniform-enough integer in [0, bound)."""
        return self.next_u64() % bound

    def next_double(self) -> float:
        """Float in [0, 1)."""
        return (self.next_u64() >> 11) * (1.0 / (1 << 53))

    def next_gaussian(self) -> float:
        """Approximately standard normal: the sum of twelve uniform numbers, minus six."""
        total = 0.0
        for _ in range(12):
            total += self.next_double()
        return total - 6.0

    def shuffle(self, items: list) -> None:
        for i in range(len(items) - 1, 0, -1):
            j = self.next_int(i + 1)
            items[i], items[j] = items[j], items[i]
