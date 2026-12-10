"""Write-ahead logging with ARIES-style recovery, simplified: every change to a page is first described
by a log record (its log sequence number, transaction, page, and the value before and after), and the
log must reach disk before the page does, and before a commit returns. After a crash, recovery reads
the log on disk three times: analysis finds the transactions that never committed, redo repeats every
logged change the disk pages lack, and undo rolls back the uncommitted ones, logging each step."""

from algoviz import Tracer

TXN, PAGE, BEFORE, AFTER = 0, 1, 2, 3  # the columns of the log
VALUE, PAGE_LSN = 0, 1  # the columns of the buffer and the disk
LAST_LSN = 0  # the column of the transactions table
UPDATE, COMMIT, COMPENSATION = 0, 1, 2  # kinds of log record
FLUSHED_MARK = ["idle", "done", "target"]  # how a record of each kind is marked once it is on disk


class Database:
    def __init__(self, t: Tracer, values: list[int], log_size: int) -> None:
        self.t = t
        self.pages = len(values)  # pages are numbered from 1
        pages = [f"page {p}" for p in range(1, self.pages + 1)]
        self.log = t.table("log", [], ["txn", "page", "before", "after"])  # grows a row per new LSN
        self.buffer = t.table("buffer", pages, ["value", "page LSN"])  # pages in memory
        self.disk = t.table("disk", pages, ["value", "page LSN"])
        self.kind = [UPDATE] * (log_size + 1)  # by LSN; LSNs start at 1
        self.next_lsn = 1
        self.flushed = 0  # the log is on disk up to this LSN
        t.set("flushed to LSN", self.flushed)
        for p in range(self.pages):
            self.disk.set(p, VALUE, values[p])
            self.disk.set(p, PAGE_LSN, 0)
            self.buffer.set(p, VALUE, values[p])
            self.buffer.set(p, PAGE_LSN, 0)

    # -- normal processing ---------------------------------------------------------------

    def append(self, kind: int, txn: int, page: int, before: int, after: int) -> int:
        """Add a record to the log tail in memory and return its LSN. A commit has no page, and a
        compensation record no before value."""
        lsn = self.next_lsn
        self.next_lsn += 1
        self.kind[lsn] = kind
        if lsn > self.log.rows():  # a slot freed by a crash is reused
            self.log.add_row(f"LSN {lsn}")
        self.log.set(lsn - 1, TXN, txn)
        if kind != COMMIT:
            self.log.set(lsn - 1, PAGE, page)
            if kind == UPDATE:
                self.log.set(lsn - 1, BEFORE, before)
            self.log.set(lsn - 1, AFTER, after)
        self.log.mark(lsn - 1, TXN, "frontier")
        return lsn

    def update(self, txn: int, page: int, value: int) -> None:
        """Log the change, then make it in the page in memory, stamped with the record's LSN."""
        before = self.buffer.get(page - 1, VALUE)
        lsn = self.append(UPDATE, txn, page, before, value)
        self.buffer.set(page - 1, VALUE, value)
        self.buffer.set(page - 1, PAGE_LSN, lsn)
        self.buffer.mark(page - 1, VALUE, "frontier")  # dirty: newer than the disk

    def commit(self, txn: int) -> None:
        """A transaction has committed once its commit record is on disk."""
        lsn = self.append(COMMIT, txn, 0, 0, 0)
        self.t.note(f"T{txn} commits: its commit record, LSN {lsn}, must be on disk before the commit returns, "
                    "so the log is flushed")
        self.flush(lsn)

    def flush(self, upto: int) -> None:
        """Write the log tail to disk, up to and including LSN `upto`."""
        for lsn in range(self.flushed + 1, upto + 1):
            self.log.mark(lsn - 1, TXN, FLUSHED_MARK[self.kind[lsn]])
        self.flushed = upto
        self.t.set("flushed to LSN", self.flushed)

    def write_page(self, page: int) -> None:
        """The buffer manager writes a page to disk, perhaps with uncommitted changes in it. The
        write-ahead rule: first the log, up to the page's LSN."""
        page_lsn = self.buffer.get(page - 1, PAGE_LSN)
        if page_lsn > self.flushed:
            self.t.note(f"Page {page} holds the change of LSN {page_lsn}, which is not on disk yet: "
                        "the log goes first")
            self.flush(page_lsn)
        value = self.buffer.get(page - 1, VALUE)
        self.disk.set(page - 1, VALUE, value)
        self.disk.set(page - 1, PAGE_LSN, page_lsn)
        self.buffer.mark(page - 1, VALUE, "idle")

    def crash(self) -> None:
        """Memory is lost: the buffer and the log tail that was never flushed."""
        lost = self.next_lsn - 1 - self.flushed
        if lost == 0:
            self.t.note("Crash: the pages in memory are lost. Every log record had reached disk")
        elif lost == 1:
            self.t.note("Crash: the pages in memory are lost, and so is the one log record never flushed")
        else:
            self.t.note(f"Crash: the pages in memory are lost, and so are the {lost} log records never flushed")
        for lsn in range(self.flushed + 1, self.next_lsn):
            for column in (TXN, PAGE, BEFORE, AFTER):
                self.log.clear(lsn - 1, column)
            self.log.mark(lsn - 1, TXN, "idle")
        self.next_lsn = self.flushed + 1  # the log goes on from the end of what is on disk
        for p in range(self.pages):
            self.buffer.clear(p, VALUE)
            self.buffer.clear(p, PAGE_LSN)
            self.buffer.mark(p, VALUE, "idle")

    # -- recovery ------------------------------------------------------------------------

    def analysis(self, transactions: int) -> list[bool]:
        """Scan the log on disk: find each transaction's last record, and whether it committed. Return
        which transactions are losers, that must be rolled back."""
        table = self.t.table("transactions", [f"T{n}" for n in range(1, transactions + 1)], ["last LSN"])
        seen = [False] * (transactions + 1)
        committed = [False] * (transactions + 1)
        for lsn in range(1, self.flushed + 1):
            txn = self.log.get(lsn - 1, TXN)
            seen[txn] = True
            table.set(txn - 1, LAST_LSN, lsn)
            if self.kind[lsn] == COMMIT:
                committed[txn] = True
                table.mark(txn - 1, LAST_LSN, "done")
        losers = [seen[txn] and not committed[txn] for txn in range(transactions + 1)]
        names = [f"T{txn}" for txn in range(1, transactions + 1) if losers[txn]]
        for txn in range(1, transactions + 1):
            if losers[txn]:
                table.mark(txn - 1, LAST_LSN, "rejected")
        if len(names) == 1:
            self.t.note(f"Analysis: {names[0]} never committed, so its changes must be rolled back")
        elif names:
            self.t.note(f"Analysis: {', '.join(names)} never committed, so their changes must be rolled back")
        else:
            self.t.note("Analysis: every transaction in the log committed, so nothing will be rolled back")
        return losers

    def redo(self) -> None:
        """Repeat history: reapply every logged change, by winners and losers alike, unless the page on
        disk already has it, which its page LSN tells."""
        for p in range(self.pages):
            value = self.disk.get(p, VALUE)
            page_lsn = self.disk.get(p, PAGE_LSN)
            self.buffer.set(p, VALUE, value)
            self.buffer.set(p, PAGE_LSN, page_lsn)
        for lsn in range(1, self.flushed + 1):
            if self.kind[lsn] == COMMIT:
                continue
            page = self.log.get(lsn - 1, PAGE)
            page_lsn = self.buffer.get(page - 1, PAGE_LSN)
            if page_lsn >= lsn:
                self.log.mark(lsn - 1, TXN, "visited")
                self.t.note(f"Page {page} has page LSN {page_lsn}: the change of LSN {lsn} reached disk "
                            "before the crash, so redo skips it")
                continue
            after = self.log.get(lsn - 1, AFTER)
            self.buffer.set(page - 1, VALUE, after)
            self.buffer.set(page - 1, PAGE_LSN, lsn)
            self.buffer.mark(page - 1, VALUE, "frontier")
            self.log.mark(lsn - 1, TXN, "path")

    def undo(self, losers: list[bool]) -> None:
        """Roll back the losers' changes, newest first, logging each as a compensation record."""
        for lsn in range(self.flushed, 0, -1):
            if self.kind[lsn] != UPDATE:
                continue
            txn = self.log.get(lsn - 1, TXN)
            if not losers[txn]:
                continue
            page = self.log.get(lsn - 1, PAGE)
            before = self.log.get(lsn - 1, BEFORE)
            clr = self.append(COMPENSATION, txn, page, 0, before)
            self.buffer.set(page - 1, VALUE, before)
            self.buffer.set(page - 1, PAGE_LSN, clr)
            self.buffer.mark(page - 1, VALUE, "frontier")
            self.log.mark(lsn - 1, TXN, "rejected")
            self.t.note(f"Undo LSN {lsn}: page {page} gets back {before}, and LSN {clr} records that, "
                        "so a crash during recovery never undoes it twice")
        if self.next_lsn - 1 > self.flushed:
            self.flush(self.next_lsn - 1)


def wal(t: Tracer, values: list[int], transactions: int, log_size: int, ops: list[list]) -> Database:
    """Run the operations, crash, recover, and return the database. An operation is ["update", T, page,
    value], ["commit", T] or ["write", page] (the buffer manager writes a page to disk); transactions and
    pages are numbered from 1. The log has room for log_size records."""
    db = Database(t, values, log_size)
    for op in ops:
        if op[0] == "update":
            db.update(op[1], op[2], op[3])
        elif op[0] == "commit":
            db.commit(op[1])
        else:
            db.write_page(op[1])
    db.crash()
    losers = db.analysis(transactions)
    db.redo()
    db.undo(losers)
    t.note("Recovery is complete: the pages hold every committed change and nothing else")
    return db


def run(input: dict, t: Tracer) -> None:
    t.legend("frontier", "Not on disk")
    t.legend("done", "Committed")
    t.legend("path", "Redone")
    t.legend("visited", "Already on disk")
    t.legend("rejected", "Rolled back")
    t.legend("target", "Compensation")
    wal(t, input["values"], input["transactions"], input["log_size"], input["ops"])
