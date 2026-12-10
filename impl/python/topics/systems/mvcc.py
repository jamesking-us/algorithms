"""Multiversion concurrency control under snapshot isolation: a write never overwrites a value but adds
a new version, stamped with the commit time from which it is valid; the version it replaces is
stamped as ending then. A transaction reads the database as of the moment it began, its snapshot, by
picking for each key the version whose lifetime contains that moment, so readers never wait for
writers. Of two concurrent transactions that write the same key, the first to commit wins and the
other aborts. Versions no running transaction can see are garbage, and vacuum frees their slots."""

from algoviz import Tracer

KEY, VALUE, BEGIN, END = 0, 1, 2, 3  # the columns of the versions table; an empty end means "still current"
SNAPSHOT, COMMIT, WRITES = 0, 1, 2  # the columns of the transactions table; WRITES + k - 1 holds key k
WAITING, ACTIVE, COMMITTED, ABORTED = 0, 1, 2, 3  # what a transaction is doing


class Database:
    def __init__(self, t: Tracer, initial: list[int], slots: int, transactions: int) -> None:
        self.t = t
        self.keys = len(initial)  # keys are numbered from 1
        self.versions = t.table("versions", [f"slot {s + 1}" for s in range(slots)], ["key", "value", "begin", "end"])
        self.txns = t.table("transactions", [f"T{n + 1}" for n in range(transactions)],
                            ["snapshot", "commit"] + [f"key {k + 1}" for k in range(self.keys)])
        self.used = [False] * slots
        self.status = [WAITING] * transactions
        self.snapshot = [0] * transactions
        self.writes = [[False] * self.keys for _ in range(transactions)]  # which keys each has written
        self.clock = 0  # the time of the last commit
        t.set("clock", self.clock)
        for k in range(self.keys):  # the initial data was committed at time 0
            self.add_version(k + 1, initial[k], 0)

    def add_version(self, key: int, value: int, begin: int) -> None:
        """Put a new version in the first free slot. It has no end: it is current."""
        slot = self.used.index(False)
        self.used[slot] = True
        self.versions.set(slot, KEY, key)
        self.versions.set(slot, VALUE, value)
        self.versions.set(slot, BEGIN, begin)

    def begin(self, txn: int) -> None:
        """The snapshot is the time of the last commit: the transaction sees everything committed by then."""
        self.status[txn] = ACTIVE
        self.snapshot[txn] = self.clock
        self.txns.set(txn, SNAPSHOT, self.clock)
        self.txns.mark(txn, SNAPSHOT, "frontier")

    def read(self, txn: int, key: int) -> int:
        """The value of key as of the transaction's snapshot, or of its own write if it has made one."""
        name = f"T{txn + 1}"
        if self.writes[txn][key - 1]:
            value = self.txns.get(txn, WRITES + key - 1)
            self.t.note(f"{name} reads key {key} = {value}: its own write, which no one else can see yet")
            return value
        snap = self.snapshot[txn]
        for slot in range(len(self.used)):
            if not self.used[slot] or self.versions.get(slot, KEY) != key:
                continue
            begin = self.versions.get(slot, BEGIN)
            end = self.versions.get(slot, END)  # 0 if empty: no end yet
            if begin <= snap and (end == 0 or snap < end):
                value = self.versions.get(slot, VALUE)
                self.versions.mark(slot, VALUE, "target")
                lifetime = f"[{begin}, {end})" if end > 0 else f"from {begin} on"
                self.t.note(f"{name} reads key {key} = {value}: the version in slot {slot + 1}, valid {lifetime}, "
                            f"contains its snapshot time {snap}")
                self.versions.mark(slot, VALUE, "idle")
                return value
        raise ValueError("every key has a version visible to every snapshot")

    def write(self, txn: int, key: int, value: int) -> None:
        """Keep the write with the transaction until it commits; no one else can see it."""
        self.writes[txn][key - 1] = True
        self.txns.set(txn, WRITES + key - 1, value)

    def current(self, key: int) -> int:
        """The slot of the key's newest committed version, the one with no end."""
        for slot in range(len(self.used)):
            if not self.used[slot] or self.versions.get(slot, KEY) != key:
                continue
            if self.versions.get(slot, END) == 0:
                return slot
        raise ValueError("every key has a current version")

    def commit(self, txn: int) -> bool:
        """First committer wins: if another transaction has committed a newer version of a key this one
        wrote since its snapshot, abort. Otherwise end each old version and add the new one, all
        stamped with a new commit time. Return whether it committed."""
        name = f"T{txn + 1}"
        snap = self.snapshot[txn]
        for k in range(self.keys):
            if not self.writes[txn][k]:
                continue
            newest = self.current(k + 1)
            begin = self.versions.get(newest, BEGIN)
            if begin > snap:
                self.t.note(f"Key {k + 1} has a version committed at {begin}, after {name}'s snapshot at {snap}: "
                            f"a concurrent transaction wrote it first, so {name} aborts")
                self.finish(txn, ABORTED)
                return False
        if any(self.writes[txn]):
            self.clock += 1
            self.t.set("clock", self.clock)
            self.txns.set(txn, COMMIT, self.clock)
            self.t.note(f"{name} commits at time {self.clock}: each key it wrote gets a new version from {self.clock} "
                        f"on, and the version it replaces ends at {self.clock}")
            for k in range(self.keys):
                if self.writes[txn][k]:
                    value = self.txns.get(txn, WRITES + k)
                    old = self.current(k + 1)
                    self.versions.set(old, END, self.clock)
                    self.add_version(k + 1, value, self.clock)
        self.finish(txn, COMMITTED)
        return True

    def finish(self, txn: int, status: int) -> None:
        self.status[txn] = status
        for k in range(self.keys):
            if self.writes[txn][k]:
                self.txns.clear(txn, WRITES + k)
        self.txns.mark(txn, SNAPSHOT, "done" if status == COMMITTED else "rejected")

    def vacuum(self) -> list[int]:
        """Free every old version that no running transaction can see. Later transactions see only
        current versions, so an ended version is garbage unless a running snapshot falls in its lifetime.
        Return the slots freed."""
        running = [n for n in range(len(self.status)) if self.status[n] == ACTIVE]
        freed = []
        for slot in range(len(self.used)):
            if not self.used[slot]:
                continue
            end = self.versions.get(slot, END)
            if end == 0:
                continue  # current
            begin = self.versions.get(slot, BEGIN)
            if any(begin <= self.snapshot[n] < end for n in running):
                continue  # someone may still read it
            for column in (KEY, VALUE, BEGIN, END):
                self.versions.clear(slot, column)
            self.used[slot] = False
            freed.append(slot)
        snapshots = ", ".join(str(self.snapshot[n]) for n in running)
        plural = "s" if len(running) > 1 else ""
        seen = f"snapshot{plural} {snapshots} in use" if running else "no transaction running"
        if len(freed) == 1:
            self.t.note(f"Vacuum, with {seen}: slot {freed[0] + 1} held a version no one can see, and is free again")
        elif freed:
            self.t.note(f"Vacuum, with {seen}: slots {', '.join(str(s + 1) for s in freed)} held versions "
                        "no one can see, and are free again")
        else:
            self.t.note(f"Vacuum, with {seen}: every old version may still be read, so nothing is freed")
        return freed


def mvcc(t: Tracer, initial: list[int], slots: int, transactions: int, schedule: list[list]) -> tuple[Database, list[int]]:
    """Run the schedule and return the database and the value of every read, in order. A step is
    ["begin", T], ["read", T, key], ["write", T, key, value], ["commit", T] or ["vacuum"]; transactions
    and keys are numbered from 1."""
    db = Database(t, initial, slots, transactions)
    reads = []
    for step in schedule:
        if step[0] == "begin":
            db.begin(step[1] - 1)
        elif step[0] == "read":
            reads.append(db.read(step[1] - 1, step[2]))
        elif step[0] == "write":
            db.write(step[1] - 1, step[2], step[3])
        elif step[0] == "commit":
            db.commit(step[1] - 1)
        else:
            db.vacuum()
    return db, reads


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Running")
    t.legend("done", "Committed")
    t.legend("rejected", "Aborted")
    t.legend("target", "Read")
    mvcc(t, input["initial"], input["slots"], input["transactions"], input["schedule"])
