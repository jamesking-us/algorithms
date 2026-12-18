"""Idempotency keys: a client that gets no reply cannot tell whether its request was lost or only the
answer, so it sends the request again. A server that keeps a table of keys looks the key up first: a
key it has seen is answered from the stored result, and the side effect is not repeated. A key that is
still being worked on makes the duplicate wait, a key reused with other arguments is refused, and a key
that has expired is a new request again. The client and its lost replies are a script."""

from algoviz import TracedGrid, Tracer

TIME, KEY, SERVER, REPLY = 0, 1, 2, 3  # the columns of the client's attempts
AMOUNT, RECEIPT, EXPIRES = 0, 1, 2  # the columns of the server's key table
PAID, AT, NUMBER = 0, 1, 2  # the columns of the ledger


class Server:
    """A payment service: every charge it performs is a row of the ledger."""

    def __init__(self, keys: TracedGrid, ledger: TracedGrid, t: Tracer, work: int, ttl: int) -> None:
        self.keys = keys
        self.ledger = ledger
        self.t = t
        self.work = work  # how long a charge takes
        self.ttl = ttl  # how long a key is remembered after its charge is finished
        self.names: list[str] = []  # one entry per row of the key table
        self.amounts: list[int] = []
        self.receipts: list[int] = []
        self.finished: list[int] = []  # when the charge is done and its result stored
        self.live: list[bool] = []  # False once the key has expired
        self.charges: list[int] = []  # the operation behind each row of the ledger
        self.charged = 0

    def find(self, key: str, now: int) -> int:
        """The row of a key that is still remembered, or -1. Keys past their time are forgotten first."""
        found = -1
        for row in range(len(self.names)):
            if not self.live[row]:
                continue
            if self.finished[row] + self.ttl <= now:
                self.live[row] = False
                self.keys.set_text(row, EXPIRES, "gone")
            elif self.names[row] == key:
                found = row
        return found

    def charge(self, now: int, op: int, amount: int) -> int:
        """The side effect: take the money and write it in the ledger. Return the receipt number."""
        receipt = 101 + len(self.charges)
        row = self.ledger.add_row(f"op {op}")
        self.ledger.set(row, PAID, amount)
        self.ledger.set(row, AT, now)
        self.ledger.set(row, NUMBER, receipt)
        repeated = op in self.charges
        self.charges.append(op)
        self.charged += amount
        self.t.set("charged in total", self.charged)
        if repeated:
            for column in range(NUMBER + 1):
                self.ledger.mark(row, column, "rejected")
            self.t.note(f"Operation {op} has been charged a second time: the server could not know this request "
                        "was a retry")
        return receipt

    def handle(self, now: int, op: int, key: str, amount: int) -> tuple[str, int, int]:
        """Serve one request. Return what the server did ("act", "same", "wait" or "clash"), the receipt
        (0 if refused) and the time of the reply."""
        if key == "":  # no key: every request is new
            return "act", self.charge(now, op, amount), now + self.work
        row = self.find(key, now)
        if row < 0:
            receipt = self.charge(now, op, amount)
            row = self.keys.add_row(key)
            self.names.append(key)
            self.amounts.append(amount)
            self.receipts.append(receipt)
            self.finished.append(now + self.work)
            self.live.append(True)
            self.keys.set(row, AMOUNT, amount)
            self.keys.set(row, RECEIPT, receipt)
            self.keys.set(row, EXPIRES, now + self.work + self.ttl)
            return "act", receipt, now + self.work
        self.keys.get(row, AMOUNT)
        if self.amounts[row] != amount:  # the same key for a different request: a client bug
            self.t.note(f"Key {key} was first used to pay {self.amounts[row]}, not {amount}: the server refuses a key "
                        "reused for a different request")
            return "clash", 0, now
        self.keys.get(row, RECEIPT)
        if now < self.finished[row]:  # the first request is still running
            self.t.note(f"Key {key} is still being worked on: the duplicate waits until time {self.finished[row]} "
                        "and gets the first request's result")
            return "wait", self.receipts[row], self.finished[row]
        return "same", self.receipts[row], now


def run(input: dict, t: Tracer) -> None:
    t.legend("done", "Charged")
    t.legend("visited", "Answered from the key table")
    t.legend("frontier", "Reply lost")
    t.legend("target", "Refused")
    t.legend("rejected", "Charged twice")
    attempts = t.table("attempts", [], ["time", "key", "server", "reply"])
    keys = t.table("key table", [], ["amount", "receipt", "expires"])
    ledger = t.table("ledger", [], ["amount", "time", "receipt"])
    server = Server(keys, ledger, t, input["work"], input["ttl"])
    t.set("charged in total", 0)
    for attempt in input["attempts"]:
        now = attempt["time"]
        op = attempt["op"]
        key = attempt["key"]
        t.set("time", now)
        row = attempts.add_row(f"op {op}: pay {attempt['amount']}")
        attempts.set(row, TIME, now)
        attempts.set_text(row, KEY, key if key != "" else "-")
        did, receipt, _ = server.handle(now, op, key, attempt["amount"])
        attempts.set_text(row, SERVER, did)
        attempts.mark(row, SERVER, "done" if did == "act" else "target" if did == "clash" else "visited")
        if did == "clash":
            attempts.set_text(row, REPLY, "err")
            attempts.mark(row, REPLY, "target")
        elif attempt["lost"]:
            attempts.set_text(row, REPLY, "lost")
            attempts.mark(row, REPLY, "frontier")
        else:
            attempts.set(row, REPLY, receipt)
    ops: list[int] = []
    twice: list[int] = []
    for op in server.charges:
        if op not in ops:
            ops.append(op)
        elif op not in twice:
            twice.append(op)
    summary = f"{len(server.charges)} charges for {len(ops)} {'operation' if len(ops) == 1 else 'operations'}"
    if twice:
        t.note(f"{summary}: {', '.join('op ' + str(op) for op in twice)} paid more than once")
    else:
        t.note(f"{summary}: every operation was paid exactly once")
