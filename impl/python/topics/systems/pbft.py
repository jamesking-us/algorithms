"""Practical Byzantine fault tolerance: 3f + 1 replicas agree on the order of client requests even when
f of them lie. The primary of the current view assigns the request a sequence number in a pre-prepare.
Every backup that accepts it says so to all the others in a prepare; a replica with the pre-prepare and
2f matching prepares is prepared, and says so in a commit. With 2f + 1 matching commits it executes the
request. Any two sets of 2f + 1 replicas share an honest one, so two honest replicas can never execute
different requests at the same number. If the request is not executed in time, the replicas move to the
next view with the next primary (a view change, simplified here)."""

from algoviz import TracedGraph, TracedGrid, Tracer

PRE_PREPARE, PREPARE_A, PREPARE_B, COMMIT_A, COMMIT_B, EXECUTED, VIEW_CHANGES = range(7)  # columns of the log
DIGESTS = ["a", "b"]  # the two client requests waiting; a came first
NONE = "-"


class Replicas:
    def __init__(self, g: TracedGraph, t: Tracer, f: int, tells: list[list[str] | None]) -> None:
        self.g = g
        self.t = t
        self.f = f
        self.n = len(tells)
        self.tells = tells  # tells[i] is None for an honest replica, else what faulty i sends each replica
        self.log = t.table("log", [g.label(i) for i in range(self.n)],
                           ["pre-prepare", "prepare a", "prepare b", "commit a", "commit b", "executed", "view changes"])
        self.pre_prepared = [NONE] * self.n
        self.prepares = [[0, 0] for _ in range(self.n)]
        self.commits = [[0, 0] for _ in range(self.n)]
        self.prepared = [NONE] * self.n
        self.executed = [NONE] * self.n
        self.labelled: list[tuple[int, int]] = []  # links that carry a message label
        for i in range(self.n):
            if self.faulty(i):
                g.mark_node(i, "pivot")

    def faulty(self, i: int) -> bool:
        return self.tells[i] is not None

    def send(self, i: int, j: int, text: str) -> None:
        self.g.label_edge(i, j, text)
        if (i, j) not in self.labelled and (j, i) not in self.labelled:
            self.labelled.append((i, j))

    def clear_links(self) -> None:
        for i, j in self.labelled:
            self.g.label_edge(i, j, None)
        self.labelled = []

    def count(self, counts: list[list[int]], column: int, j: int, digest: str) -> int:
        """Replica j logs one more message for the digest; return how many it now has."""
        d = DIGESTS.index(digest)
        counts[j][d] += 1
        self.log.set(j, column + d, counts[j][d])
        return counts[j][d]

    def multicast(self, i: int, kind: str, digest: str, counts: list[list[int]], column: int) -> None:
        """Replica i sends a prepare or commit to every other replica: an honest one sends the same
        digest to all and logs its own, a faulty one sends whatever its script says."""
        if not self.faulty(i):
            self.count(counts, column, i, digest)
        for j in range(self.n):
            if j == i:
                continue
            said = digest if not self.faulty(i) else self.tells[i][j]
            if said == NONE:
                continue
            self.send(i, j, f"{kind} {said}")
            if not self.faulty(j):
                self.count(counts, column, j, said)

    def run_view(self, view: int, request: str) -> None:
        """Pre-prepare, prepare and commit in one view, for sequence number 1."""
        primary = view % self.n
        self.t.set("view", view)
        self.t.set("primary", self.g.label(primary))
        if not self.faulty(primary):
            self.g.mark_node(primary, "active")
        # Pre-prepare: the primary proposes a request for sequence number 1.
        self.clear_links()
        if not self.faulty(primary):
            self.pre_prepared[primary] = request
            self.log.set_text(primary, PRE_PREPARE, request)
        for j in range(self.n):
            if j == primary:
                continue
            said = request if not self.faulty(primary) else self.tells[primary][j]
            if said == NONE:
                continue
            self.send(primary, j, f"pre-prepare {said}")
            if not self.faulty(j):
                self.pre_prepared[j] = said
                self.log.set_text(j, PRE_PREPARE, said)
        # Prepare: every backup that has a pre-prepare tells all the others.
        self.clear_links()
        for i in range(self.n):
            if i == primary:
                continue
            if self.faulty(i) or self.pre_prepared[i] != NONE:
                self.multicast(i, "prepare", self.pre_prepared[i], self.prepares, PREPARE_A)
        for j in range(self.n):
            digest = self.pre_prepared[j]
            if not self.faulty(j) and digest != NONE and self.prepares[j][DIGESTS.index(digest)] >= 2 * self.f:
                self.prepared[j] = digest
                self.g.mark_node(j, "frontier")
        self.summarise(self.prepared, "prepared", f"the pre-prepare and 2f = {2 * self.f} matching prepares")
        # Commit: every prepared replica tells all the others; 2f + 1 matching commits let it execute.
        self.clear_links()
        for i in range(self.n):
            if self.faulty(i) or self.prepared[i] != NONE:
                self.multicast(i, "commit", self.prepared[i], self.commits, COMMIT_A)
        for j in range(self.n):
            digest = self.prepared[j]
            if not self.faulty(j) and digest != NONE and self.executed[j] == NONE \
                    and self.commits[j][DIGESTS.index(digest)] >= 2 * self.f + 1:
                self.executed[j] = digest
                self.log.set_text(j, EXECUTED, digest)
                self.g.mark_node(j, "done")
        self.summarise(self.executed, "executed", f"2f + 1 = {2 * self.f + 1} matching commits")

    def summarise(self, outcome: list[str], verb: str, needs: str) -> None:
        """Say which honest replicas reached a step, and with which request."""
        said = False
        for digest in DIGESTS:
            names = [self.g.label(j) for j in range(self.n) if not self.faulty(j) and outcome[j] == digest]
            if names:
                self.t.note(f"{', '.join(names)} {verb} {digest}: {'it has' if len(names) == 1 else 'each has'} {needs}")
                said = True
        if not said:
            self.t.note(f"No honest replica has {needs} for one request: none has {verb} anything")

    def reply(self) -> str:
        """Every replica that executed replies to the client, which accepts a result once f + 1
        replies match. Return the result, or NONE."""
        votes = [0, 0]
        result = NONE
        for i in range(self.n):
            if self.faulty(i) or self.executed[i] == NONE:
                continue
            d = DIGESTS.index(self.executed[i])
            votes[d] += 1
            self.t.set("replies", f"a: {votes[0]}, b: {votes[1]}")
            if votes[d] == self.f + 1 and result == NONE:
                result = self.executed[i]
                self.t.set("client accepts", result)
        return result

    def view_change(self, view: int) -> str:
        """The honest replicas that have not executed ask the next primary to take over. With 2f + 1
        such messages it starts the next view and re-proposes a request any of them had prepared, or
        else the oldest waiting request. Return that request, or NONE if the view change stalls."""
        self.clear_links()
        primary = (view + 1) % self.n
        votes = 0
        carried = NONE
        for i in range(self.n):
            if self.faulty(i) or self.executed[i] != NONE:
                continue
            if i != primary:
                self.send(i, primary, f"view-change {view + 1}")
            if carried == NONE:
                carried = self.prepared[i]
            if not self.faulty(primary):
                votes += 1
                self.log.set(primary, VIEW_CHANGES, votes)
        if self.faulty(primary):
            self.t.note(f"{self.g.label(primary)}, the next primary, is faulty and ignores the view change: it stalls")
            return NONE
        if votes < 2 * self.f + 1:
            self.t.note(f"Only {votes} view-change messages reach {self.g.label(primary)}, fewer than 2f + 1 = "
                        f"{2 * self.f + 1}: the view change stalls")
            return NONE
        request = carried if carried != NONE else DIGESTS[0]
        self.t.note(f"{self.g.label(primary)} has 2f + 1 = {2 * self.f + 1} view-change messages: it becomes primary "
                    f"of view {view + 1} and proposes {request} again")
        # Everything logged in the old view is dropped; the new view starts clean.
        for j in range(self.n):
            if self.faulty(j):
                continue
            for column in (PRE_PREPARE, PREPARE_A, PREPARE_B, COMMIT_A, COMMIT_B):
                self.log.clear(j, column)
            self.pre_prepared[j] = NONE
            self.prepares[j] = [0, 0]
            self.commits[j] = [0, 0]
            self.prepared[j] = NONE
            if self.executed[j] == NONE:
                self.g.mark_node(j, "idle")
        return request


def pbft(g: TracedGraph, t: Tracer, f: int, tells: list[list[str] | None]) -> list[str]:
    """Order one request. Return what each replica executed (NONE for none, and for every faulty one)."""
    replicas = Replicas(g, t, f, tells)
    request = DIGESTS[0]
    view = 0
    while True:
        replicas.run_view(view, request)
        replicas.reply()
        honest = [i for i in range(replicas.n) if not replicas.faulty(i)]
        done = [replicas.executed[i] for i in honest if replicas.executed[i] != NONE]
        if len(done) == len(honest):
            break
        if view == replicas.n - 1:
            t.note("Every replica has had a turn as primary: give up")
            break
        t.note(f"Some honest replicas have not executed anything when their timers expire: they ask for view {view + 1}")
        request = replicas.view_change(view)
        if request == NONE:
            break
        view += 1
    executed = [replicas.executed[i] for i in range(replicas.n)]
    honest_results = [executed[i] for i in range(replicas.n) if not replicas.faulty(i) and executed[i] != NONE]
    if DIGESTS[0] in honest_results and DIGESTS[1] in honest_results:
        t.note("Honest replicas executed different requests at the same sequence number: with more than f faulty "
               "replicas the quorums no longer overlap in an honest one")
    return executed


def run(input: dict, t: Tracer) -> None:
    t.legend("active", "Primary")
    t.legend("frontier", "Prepared")
    t.legend("done", "Executed")
    t.legend("pivot", "Byzantine")
    g = t.graph("replicas", input["graph"])
    n = g.size()
    tells: list[list[str] | None] = [None] * n
    for liar in input["faulty"]:
        i = [g.label(k) for k in range(n)].index(liar["replica"])
        tells[i] = liar["tells"]
    pbft(g, t, input["f"], tells)
