"""Operational transformation: two clients edit copies of one text at the same time and a server
puts their operations in one order. An operation says where it acts: insert a character at a position,
or delete the character at a position. A position is only right for the text the operation was made on,
so before an operation is applied to a copy that has already taken a concurrent one, it is transformed
against it: shifted right past an insertion before it, left past a deletion before it. Both sides
transform, and all copies end with the same text."""

from algoviz import TracedGrid, TracedText, Tracer

SERVER, OTHER = 0, 1  # the columns of the table: where an operation acts at the server, and at the other client


class Op:
    def __init__(self, kind: str, position: int, char: str, site: int) -> None:
        self.kind = kind  # "insert", "delete", or "nothing" once there is nothing left to do
        self.position = position
        self.char = char
        self.site = site  # the client that made it: 0 for A, 1 for B

    def at(self, position: int) -> "Op":
        return Op(self.kind, position, self.char, self.site)

    def describe(self) -> str:
        if self.kind == "insert":
            return f"insert {self.char} at {self.position}"
        return f"delete at {self.position}"


def transform(op: Op, against: Op) -> Op:
    """Both operations were made on the same text. Return `op` as it has to be applied to a copy on
    which `against` has already been applied."""
    if op.kind == "nothing" or against.kind == "nothing":
        return op
    if against.kind == "insert":
        if op.position < against.position:
            return op
        if op.kind == "insert" and op.position == against.position and op.site < against.site:
            return op  # two insertions at one place: the lower client goes first, on every copy
        return op.at(op.position + 1)
    if op.position < against.position or (op.kind == "insert" and op.position == against.position):
        return op
    if op.position > against.position:
        return op.at(op.position - 1)
    return Op("nothing", op.position, "", op.site)  # both deleted the same character


def apply(copy: TracedText, op: Op, state: str) -> None:
    """Carry out an operation on a copy of the text. A position past the end, which only an
    untransformed operation can have, is treated as the end."""
    if op.kind == "insert":
        position = min(op.position, copy.size())
        copy.insert(position, op.char)
        copy.mark(position, state)
    elif op.kind == "delete" and op.position < copy.size():
        copy.remove(op.position)


def show(table: TracedGrid, row: int, column: int, made: Op, applied: Op) -> None:
    """Write into the table where an operation acted on another copy."""
    if applied.kind == "nothing":
        table.set_text(row, column, "none")
        table.mark(row, column, "frontier")
        return
    table.set(row, column, applied.position)
    if applied.position != made.position:
        table.mark(row, column, "frontier")


def edit_together(a: Op, b: Op, client_a: TracedText, server: TracedText, client_b: TracedText, table: TracedGrid,
                  transforming: bool, t: Tracer) -> None:
    """One round: A and B each make an operation on the same text without knowing of the other's.
    The server takes A's first."""
    t.set("phase", "both clients edit")
    row_a = table.add_row("A: " + a.describe())
    apply(client_a, a, "done")
    row_b = table.add_row("B: " + b.describe())
    apply(client_b, b, "done")

    t.set("phase", "the server orders them")
    apply(server, a, "path")
    show(table, row_a, SERVER, a, a)
    b_after_a = transform(b, a) if transforming else b  # B did not know of a when it made b
    apply(server, b_after_a, "path")
    show(table, row_b, SERVER, b, b_after_a)

    t.set("phase", "the clients catch up")
    apply(client_a, b_after_a, "path")  # A is where the server was when it applied b
    show(table, row_b, OTHER, b, b_after_a)
    a_after_b = transform(a, b) if transforming else a  # B has applied its own b already
    apply(client_b, a_after_b, "path")
    show(table, row_a, OTHER, a, a_after_b)


def read(step: dict, site: int) -> Op:
    return Op(step["do"], step["at"], step["char"] if step["do"] == "insert" else "", site)


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Typed on this copy")
    t.legend("path", "Arrived from elsewhere")
    t.legend("frontier", "Changed by transformation")
    client_a = t.text("client A", input["text"])
    server = t.text("server", input["text"])
    client_b = t.text("client B", input["text"])
    table = t.table("where each operation acts", [], ["at the server", "at the other client"])
    transforming = input["transform"]
    for step in input["rounds"]:
        edit_together(read(step["A"], 0), read(step["B"], 1), client_a, server, client_b, table, transforming, t)
        if client_a.to_string() != client_b.to_string():
            break
    a = client_a.to_string()
    b = client_b.to_string()
    if a != b or a != server.to_string():
        t.note(f"The copies have diverged: A reads {a}, the server reads {server.to_string()} and B reads {b}. "
               "A position made on one text was used on another")
    elif transforming:
        t.note(f"All three copies read {a}. On each copy, an operation that arrived from elsewhere was first "
               "adjusted for what that copy had already taken")
    else:
        t.note(f"All three copies read {a}, with nothing transformed: this time the operations happened to give "
               "the same text in either order")
