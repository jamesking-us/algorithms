"""Perfect hashing (FKS): a static set of n keys in O(n) space with lookups that read two
places. A first hash splits the keys into n buckets; a bucket of b keys gets its own table of
b^2 slots and its own hash, drawn at random until no two of its keys collide."""

from algoviz import Prng, Tracer

PRIME = 101  # keys must be smaller than this
COLUMNS = ["keys", "slots", "a", "b", "tries"]


def universal(a: int, b: int, key: int, size: int) -> int:
    """A member of the universal family: ((a * key + b) mod 101) mod size."""
    return (a * key + b) % PRIME % size


class PerfectHashSet:
    """A set of distinct keys below 101, fixed when it is built."""

    def __init__(self, t: Tracer, keys: list[int], seed: int) -> None:
        self.t = t
        self.prng = Prng(seed)
        n = len(keys)
        self.first = t.buckets("first level", n)
        self.a, self.b = self._first_level(keys)
        self.params = t.table("second-level hashes", [str(j) for j in range(n)], COLUMNS)
        self.starts: list[int] = []  # where each bucket's table begins in the second level
        self.sizes: list[int] = []
        labels: list[str] = []
        for j in range(n):
            size = self.first.size(j) * self.first.size(j)
            self.starts.append(len(labels))
            self.sizes.append(size)
            labels.extend(f"{j}.{s}" for s in range(size))
        self.second = t.buckets("second level", len(labels), labels)
        for j in range(n):
            self._second_level(j)

    def _draw(self) -> tuple[int, int]:
        """A random member of the universal family: 1 <= a < 101, 0 <= b < 101."""
        a = 1 + self.prng.next_int(PRIME - 1)
        b = self.prng.next_int(PRIME)
        return a, b

    def _first_level(self, keys: list[int]) -> tuple[int, int]:
        """Hash every key into one of n chains, again until the squares of their lengths sum to at most 4n."""
        n = len(keys)
        while True:
            a, b = self._draw()
            self.t.set("h", f"(({a}*x + {b}) mod {PRIME}) mod {n}")
            for key in keys:
                self.first.put(universal(a, b, key, n), key)
            space = sum(self.first.size(j) * self.first.size(j) for j in range(n))
            self.t.set("second-level slots", f"sum of squares = {space}, at most {4 * n}")
            if space <= 4 * n:
                return a, b
            self.t.note(f"The buckets are too uneven: {space} slots would be more than {4 * n}. Draw another first hash")
            self.first.resize(n)

    def _second_level(self, j: int) -> None:
        """Give bucket j a table of b^2 slots and draw hashes until its keys land in different slots."""
        count = self.first.size(j)
        self.params.set(j, 0, count)
        self.params.set(j, 1, self.sizes[j])
        if count == 0:
            return
        tries = 0
        while True:
            tries += 1
            a, b = self._draw()
            self.params.set(j, 2, a)
            self.params.set(j, 3, b)
            self.params.set(j, 4, tries)
            self.t.set("h", f"(({a}*x + {b}) mod {PRIME}) mod {self.sizes[j]}")
            placed: list[int] = []
            for i in range(count):
                key = self.first.key(j, i)
                slot = self.starts[j] + universal(a, b, key, self.sizes[j])
                self.second.probe(slot)
                if self.second.size(slot) == 1:
                    self.t.note(f"{key} collides with {self.second.peek_key(slot, 0)} in slot {j}.{slot - self.starts[j]}: empty this table and draw again")
                    for taken in placed:
                        self.second.remove(taken, 0)
                    break
                self.second.put(slot, key)
                placed.append(slot)
            if len(placed) == count:
                return

    def contains(self, key: int) -> bool:
        """Two reads: the key's row of parameters, then one slot of the second level."""
        n = self.first.count()
        j = universal(self.a, self.b, key, n)
        self.t.set("h", f"(({self.a}*{key} + {self.b}) mod {PRIME}) mod {n} = {j}")
        if self.sizes[j] == 0:
            self.params.get(j, 1)
            self.t.note(f"Bucket {j} has no keys, so {key} is not in the set")
            return False
        a = self.params.get(j, 2)
        b = self.params.get(j, 3)
        slot = universal(a, b, key, self.sizes[j])
        self.t.set("h", f"(({a}*{key} + {b}) mod {PRIME}) mod {self.sizes[j]} = {slot}")
        at = self.starts[j] + slot
        self.second.probe(at)
        if self.second.size(at) == 1 and self.second.key(at, 0) == key:
            return True
        self.t.note(f"{key} is not in the set: slot {j}.{slot} is the only place it could be")
        return False

    def slots(self) -> int:
        """The size of the second level."""
        return self.second.count()

    def to_list(self) -> list[int]:
        """Every key in the second level, slot by slot, untraced."""
        return [self.second.peek_key(s, 0) for s in range(self.second.count()) if self.second.size(s) == 1]


def run(input: dict, t: Tracer) -> None:
    keys = PerfectHashSet(t, input["keys"], input["seed"])
    for key in input["lookups"]:
        keys.contains(key)
