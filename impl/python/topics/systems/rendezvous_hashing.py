"""Rendezvous hashing (highest random weight): a key scores every server with a hash of the pair
and belongs to the server with the highest score. When a server leaves, only its own keys move,
each to its runner-up; when one joins, it takes only the keys on which it now scores highest."""

from algoviz import Tracer


def hash_of(text: str) -> int:
    """A 32-bit number computed from every letter of the text, then scrambled so that texts
    differing in one letter get unrelated numbers."""
    h = 0
    for letter in text:
        h = (h * 37 + ord(letter)) & 0xFFFFFFFF  # keep 32 bits: the same in every language
    h ^= h >> 16
    h = (h * 0x85EBCA6B) & 0xFFFFFFFF
    h ^= h >> 13
    h = (h * 0xC2B2AE35) & 0xFFFFFFFF
    h ^= h >> 16
    return h


def score(key: str, server: str) -> int:
    """The weight of a key on a server: a hash of the two names together, from 0 to 999."""
    return hash_of(f"{key}@{server}") % 1000


class Rendezvous:
    def __init__(self, t: Tracer, servers: list[str], keys: list[str]) -> None:
        self.t = t
        self.servers = servers  # every server that may ever be up: its number is its place here
        self.keys = keys
        self.scores = t.table("scores", keys, servers)
        self.holders = t.buckets("servers", len(servers), servers)
        self.up = [False] * len(servers)
        self.left = [False] * len(servers)  # has left at some time, so its column is struck out
        self.owner = [-1] * len(keys)

    def place(self, k: int) -> int:
        """Score key k on every server that is up and give it to the highest. Ties go to the earlier server."""
        best = -1
        best_score = -1
        for s in range(len(self.servers)):
            if self.up[s]:
                value = score(self.keys[k], self.servers[s])
                self.scores.set(k, s, value)
                if value > best_score:
                    best, best_score = s, value
        self.assign(k, best)
        return best

    def assign(self, k: int, s: int) -> None:
        """Move key k to server s: out of its old server's list, into the new one's."""
        old = self.owner[k]
        if old >= 0:
            if self.up[old]:
                self.scores.mark(k, old, "idle")  # a server that has gone keeps its column struck out
            for i in range(self.holders.size(old)):
                if self.holders.peek_key(old, i) == k:
                    self.holders.remove(old, i)
                    break
        self.owner[k] = s
        self.scores.mark(k, s, "done")
        self.holders.put(s, k, label=self.keys[k])

    def leave(self, s: int) -> int:
        """Take a server away. Each of its keys goes to the best of the servers still up, read from
        the scores already known; no other key moves. Return how many keys moved."""
        self.up[s] = False
        self.left[s] = True
        for k in range(len(self.keys)):
            self.scores.mark(k, s, "rejected")
        moved = 0
        for k in range(len(self.keys)):
            if self.owner[k] != s:
                continue
            best = -1
            best_score = -1
            for other in range(len(self.servers)):
                if self.up[other]:
                    value = self.scores.get(k, other)
                    if value > best_score:
                        best, best_score = other, value
            self.assign(k, best)
            moved += 1
        return moved

    def join(self, s: int) -> int:
        """Bring a server up. It scores every key, and takes a key only where it beats the key's
        present owner. Return how many keys moved."""
        self.up[s] = True
        moved = 0
        for k in range(len(self.keys)):
            if self.left[s]:
                self.scores.mark(k, s, "idle")
            value = score(self.keys[k], self.servers[s])
            self.scores.set(k, s, value)
            current = self.scores.get(k, self.owner[k])
            if value > current or (value == current and s < self.owner[k]):
                self.assign(k, s)
                moved += 1
        self.left[s] = False
        return moved

    def lookup(self, k: int) -> int:
        """Find a key's server as a client would: the highest score among the servers that are up."""
        best = -1
        best_score = -1
        for s in range(len(self.servers)):
            if self.up[s]:
                value = self.scores.get(k, s)
                if value > best_score:
                    best, best_score = s, value
        self.t.note(f"{self.keys[k]} scores {best_score} on {self.servers[best]}, higher than on any other server that is up")
        return best

    def count_up(self) -> int:
        return sum(1 for s in range(len(self.servers)) if self.up[s])

    def moved_by_modulo(self, before: int, after: int) -> int:
        """How many keys would change server under `hash mod servers` when the number of servers changes."""
        return sum(1 for key in self.keys if hash_of(key) % before != hash_of(key) % after)

    def owners(self) -> list[str]:
        """The server each key is on, untraced."""
        return [self.servers[s] for s in self.owner]


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Highest score: owner")
    t.legend("rejected", "Server gone")
    servers = input["servers"]
    hrw = Rendezvous(t, servers, input["keys"])
    for name in input["up"]:
        hrw.up[servers.index(name)] = True
    for k in range(len(hrw.keys)):
        hrw.place(k)
    for op, what in input["operations"]:
        before = hrw.count_up()
        if op == "leave" and hrw.up[servers.index(what)] and before > 1:
            moved = hrw.leave(servers.index(what))
            modulo = hrw.moved_by_modulo(before, before - 1)
            t.note(f"{moved} of {len(hrw.keys)} keys moved off {what}. Under hash mod servers, going from {before} to {before - 1} would move {modulo}")
        elif op == "join" and not hrw.up[servers.index(what)]:
            moved = hrw.join(servers.index(what))
            modulo = hrw.moved_by_modulo(before, before + 1)
            t.note(f"{moved} of {len(hrw.keys)} keys moved to {what}. Under hash mod servers, going from {before} to {before + 1} would move {modulo}")
        elif op == "lookup":
            hrw.lookup(hrw.keys.index(what))
