"""Text CRDT (a replicated growable array): several replicas of one text are edited at the same time,
with no lock and no server deciding the order. Every character has an identity that never changes, made
of a counter and the replica that typed it. An insertion names the character it goes after, and a
deletion names the character it removes, which stays in the list as a tombstone so that later operations
can still refer to it. Replicas apply each other's operations in whatever order they arrive and end with
the same text."""

from algoviz import TracedGrid, TracedNode, Tracer

SITES = 4  # an identity is counter * SITES + site, so identities compare by counter, then by site
SITE_NAMES = "sAB"  # site 0 wrote the starting text, sites 1 and 2 are the replicas A and B
START = 0  # the identity of the marker before the first character


def id_name(identity: int) -> str:
    """An identity as it is shown: the site and the counter, such as A5."""
    return SITE_NAMES[identity % SITES] + str(identity // SITES)


class Operation:
    def __init__(self, insert: bool, identity: int, reference: int, char: str) -> None:
        self.insert = insert  # an insertion or a deletion
        self.identity = identity  # of the new character (0 for a deletion)
        self.reference = reference  # the character to insert after, or the character to delete
        self.char = char
        self.number = -1  # its row in the table of operations, once it has one

    def describe(self) -> str:
        if self.insert:
            return f"{id_name(self.identity)}: put {self.char} after {id_name(self.reference)}"
        return f"delete {id_name(self.reference)}"


class Replica:
    def __init__(self, site: int, start: str, t: Tracer) -> None:
        self.site = site
        self.clock = len(start)  # the largest counter this replica has seen
        self.ids = [START]  # the identity of every element, in text order; element 0 is the start marker
        self.chars = ["^"]
        self.deleted = [False]
        self.waiting: list[Operation] = []  # operations that arrived before the character they refer to
        self.nodes = t.nodes("replica " + SITE_NAMES[site], "list")
        self.picture: list[TracedNode] = [self.nodes.create(0, "^")]
        for k in range(len(start)):
            self.place(k + 1, (k + 1) * SITES, start[k])

    def text(self) -> str:
        """What a reader of this replica sees: the characters that are not deleted."""
        return "".join(self.chars[k] for k in range(1, len(self.ids)) if not self.deleted[k])

    def find(self, identity: int) -> int:
        """Where the element with this identity is, or -1 if it has not arrived here."""
        for k in range(len(self.ids)):
            if self.ids[k] == identity:
                return k
        return -1

    def visible(self, position: int) -> int:
        """The element that is visible character number `position`, counting from 1; 0 is the start marker."""
        k = 0
        seen = 0
        while seen < position:
            k += 1
            if not self.deleted[k]:
                seen += 1
        return k

    def place(self, at: int, identity: int, char: str) -> None:
        """Put a new element at index `at` of the list."""
        node = self.nodes.create(identity // SITES, char)
        node.note(id_name(identity))
        if at < len(self.picture):
            node.next = self.picture[at]
        self.picture[at - 1].next = node
        self.ids.insert(at, identity)
        self.chars.insert(at, char)
        self.deleted.insert(at, False)
        self.picture.insert(at, node)

    def type(self, position: int, char: str) -> Operation:
        """The user of this replica types a character after visible character `position` (0: at the start)."""
        self.clock += 1
        operation = Operation(True, self.clock * SITES + self.site, self.ids[self.visible(position)], char)
        self.apply(operation)
        return operation

    def erase(self, position: int) -> Operation:
        """The user of this replica deletes visible character number `position`, counting from 1."""
        operation = Operation(False, 0, self.ids[self.visible(position)], "")
        self.apply(operation)
        return operation

    def apply(self, operation: Operation) -> bool:
        """Apply an operation, local or from another replica. Return False, changing nothing, if the
        character it refers to has not arrived here yet."""
        at = self.find(operation.reference)
        if at < 0:
            return False
        if not operation.insert:
            self.deleted[at] = True
            self.picture[at].mark("rejected")  # a tombstone: hidden from readers, kept as an anchor
            return True
        self.clock = max(self.clock, operation.identity // SITES)
        at += 1
        # Others may have inserted after the same character. The larger identity goes first, on every
        # replica, so skip the elements here that outrank the new one.
        while at < len(self.ids) and self.ids[at] > operation.identity:
            at += 1
        self.place(at, operation.identity, operation.char)
        self.picture[at].mark("done")
        return True

    def receive(self, operation: Operation) -> list[Operation]:
        """Take an operation from the network. Return the operations that could now be applied: this
        one and any that were waiting for it, or none if it has to wait itself."""
        if not self.apply(operation):
            self.waiting.append(operation)
            return []
        applied = [operation]
        progress = True
        while progress:
            progress = False
            for k in range(len(self.waiting)):
                if self.apply(self.waiting[k]):
                    applied.append(self.waiting.pop(k))
                    progress = True
                    break
        return applied


class Session:
    """Two replicas, the operations they have made, and a table of where each operation has got to."""

    def __init__(self, start: str, t: Tracer) -> None:
        self.t = t
        self.replicas = [Replica(1, start, t), Replica(2, start, t)]
        self.operations: list[Operation] = []
        self.delivered: list[list[bool]] = []  # for each operation, whether each replica has been sent it
        self.table = t.table("operations", [], ["at A", "at B"])
        self.show_text()

    def show_text(self) -> None:
        for replica in self.replicas:
            self.t.set(SITE_NAMES[replica.site] + " reads", replica.text())

    def made(self, operation: Operation, by: int) -> None:
        """Record an operation that replica `by` has just made and applied to itself."""
        row = self.table.add_row(operation.describe())
        operation.number = row
        self.operations.append(operation)
        self.delivered.append([r == by for r in range(2)])
        self.table.set_text(row, by, "made")
        self.table.mark(row, by, "done")
        self.table.set_text(row, 1 - by, "...")
        self.table.mark(row, 1 - by, "frontier")
        self.show_text()

    def deliver(self, number: int, to: int) -> None:
        """The network hands operation `number` to replica `to`."""
        if self.delivered[number][to]:
            return
        self.delivered[number][to] = True
        applied = self.replicas[to].receive(self.operations[number])
        if not applied:
            self.table.set_text(number, to, "wait")
            self.table.mark(number, to, "visited")
            self.t.note(f"Replica {SITE_NAMES[to + 1]} has not yet seen {id_name(self.operations[number].reference)}, "
                        "which this operation refers to: it is set aside until that character arrives")
        for operation in applied:
            self.table.set_text(operation.number, to, "ok")
            self.table.mark(operation.number, to, "done")
        self.show_text()


def run(input: dict, t: Tracer) -> None:
    t.legend("rejected", "Deleted: a tombstone")
    t.legend("done", "Applied")
    t.legend("frontier", "On its way")
    t.legend("visited", "Waiting for its anchor")
    session = Session(input["start"], t)
    for step in input["steps"]:
        if step["do"] == "deliver":
            session.deliver(step["operation"] - 1, "AB".index(step["to"]))
            continue
        by = "AB".index(step["at"])
        if step["do"] == "insert":
            session.made(session.replicas[by].type(step["position"], step["char"]), by)
        else:
            session.made(session.replicas[by].erase(step["position"]), by)
    for number in range(len(session.operations)):  # whatever is still on its way arrives in the end
        for to in range(2):
            session.deliver(number, to)
    a = session.replicas[0].text()
    b = session.replicas[1].text()
    if a != b:
        t.note(f"The replicas disagree: A reads {a} and B reads {b}")
    elif "meant" in input and a != input["meant"]:
        t.note(f"Both replicas read {a}. They agree, but each author meant {input['meant']}: the same text "
               "everywhere is all that is promised, not the text anyone wanted")
    else:
        t.note(f"Both replicas read {a}: the same operations, applied in different orders, gave the same text")
