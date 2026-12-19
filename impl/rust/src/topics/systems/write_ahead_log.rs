//! Write-ahead logging with ARIES-style recovery, simplified: every change to a page is first described
//! by a log record (its log sequence number, transaction, page, and the value before and after), and the
//! log must reach disk before the page does, and before a commit returns. After a crash, recovery reads
//! the log on disk three times: analysis finds the transactions that never committed, redo repeats every
//! logged change the disk pages lack, and undo rolls back the uncommitted ones, logging each step.

use algoviz::prelude::*;

// the columns of the log
const TXN: usize = 0;
const PAGE: usize = 1;
const BEFORE: usize = 2;
const AFTER: usize = 3;
// the columns of the buffer and the disk
const VALUE: usize = 0;
const PAGE_LSN: usize = 1;
const LAST_LSN: usize = 0; // the column of the transactions table

/// Kinds of log record.
#[derive(Clone, Copy, PartialEq)]
enum Kind {
    Update,
    Commit,
    Compensation,
}

/// How a record of each kind is marked once on disk.
fn flushed_mark(kind: Kind) -> &'static str {
    match kind {
        Kind::Update => "idle",
        Kind::Commit => "done",
        Kind::Compensation => "target",
    }
}

fn numbered(prefix: &str, count: i64) -> Vec<String> {
    (1..=count).map(|k| format!("{prefix}{k}")).collect()
}

struct Database {
    t: Tracer,
    pages: i64, // pages are numbered from 1
    log: TracedGrid,
    buffer: TracedGrid,
    disk: TracedGrid,
    kind: Vec<Kind>, // by LSN; LSNs start at 1
    next_lsn: i64,
    flushed: i64, // the log is on disk up to this LSN
}

impl Database {
    fn new(t: &Tracer, values: &[i64], log_size: i64) -> Database {
        let pages = values.len() as i64;
        let log = t.table("log", &numbered("LSN ", 0), &["txn", "page", "before", "after"]); // grows a row per new LSN
        let mut buffer = t.table("buffer", &numbered("page ", pages), &["value", "page LSN"]); // pages in memory
        let mut disk = t.table("disk", &numbered("page ", pages), &["value", "page LSN"]);
        let flushed = 0;
        t.set("flushed to LSN", flushed);
        for p in 0..values.len() {
            disk.set(p, VALUE, values[p]);
            disk.set(p, PAGE_LSN, 0);
            buffer.set(p, VALUE, values[p]);
            buffer.set(p, PAGE_LSN, 0);
        }
        Database {
            t: t.clone(),
            pages,
            log,
            buffer,
            disk,
            kind: vec![Kind::Update; log_size as usize + 1],
            next_lsn: 1,
            flushed,
        }
    }

    // -- normal processing --------------------------------------------------------------------

    /// Log the change, then make it in the page in memory, stamped with the record's LSN.
    fn update(&mut self, txn: i64, page: i64, value: i64) {
        let before = self.buffer.get(page - 1, VALUE);
        let lsn = self.append(Kind::Update, txn, page, before, value);
        self.buffer.set(page - 1, VALUE, value);
        self.buffer.set(page - 1, PAGE_LSN, lsn);
        self.buffer.mark(page - 1, VALUE, "frontier"); // dirty: newer than the disk
    }

    /// A transaction has committed once its commit record is on disk.
    fn commit(&mut self, txn: i64) {
        let lsn = self.append(Kind::Commit, txn, 0, 0, 0);
        self.t.note(format!(
            "T{txn} commits: its commit record, LSN {lsn}, must be on disk before the commit returns, so the log is flushed"
        ));
        self.flush(lsn);
    }

    /// The buffer manager writes a page to disk, perhaps with uncommitted changes in it. The write-ahead
    /// rule: first the log, up to the page's LSN.
    fn write_page(&mut self, page: i64) {
        let page_lsn = self.buffer.get(page - 1, PAGE_LSN);
        if page_lsn > self.flushed {
            self.t.note(format!(
                "Page {page} holds the change of LSN {page_lsn}, which is not on disk yet: the log goes first"
            ));
            self.flush(page_lsn);
        }
        let value = self.buffer.get(page - 1, VALUE);
        self.disk.set(page - 1, VALUE, value);
        self.disk.set(page - 1, PAGE_LSN, page_lsn);
        self.buffer.mark(page - 1, VALUE, "idle");
    }

    /// Memory is lost: the buffer and the log tail that was never flushed.
    fn crash(&mut self) {
        let lost = self.next_lsn - 1 - self.flushed;
        if lost == 0 {
            self.t.note("Crash: the pages in memory are lost. Every log record had reached disk");
        } else if lost == 1 {
            self.t.note("Crash: the pages in memory are lost, and so is the one log record never flushed");
        } else {
            self.t
                .note(format!("Crash: the pages in memory are lost, and so are the {lost} log records never flushed"));
        }
        for lsn in self.flushed + 1..self.next_lsn {
            for column in [TXN, PAGE, BEFORE, AFTER] {
                self.log.clear(lsn - 1, column);
            }
            self.log.mark(lsn - 1, TXN, "idle");
        }
        self.next_lsn = self.flushed + 1; // the log goes on from the end of what is on disk
        for p in 0..self.pages {
            self.buffer.clear(p, VALUE);
            self.buffer.clear(p, PAGE_LSN);
            self.buffer.mark(p, VALUE, "idle");
        }
    }

    // -- recovery -----------------------------------------------------------------------------

    /// Scan the log on disk: find each transaction's last record, and whether it committed. Return which
    /// transactions are losers, that must be rolled back.
    fn analysis(&self, transactions: usize) -> Vec<bool> {
        let mut table = self.t.table("transactions", &numbered("T", transactions as i64), &["last LSN"]);
        let mut seen = vec![false; transactions + 1];
        let mut committed = vec![false; transactions + 1];
        for lsn in 1..=self.flushed {
            let txn = self.log.get(lsn - 1, TXN) as usize;
            seen[txn] = true;
            table.set(txn - 1, LAST_LSN, lsn);
            if self.kind[lsn as usize] == Kind::Commit {
                committed[txn] = true;
                table.mark(txn - 1, LAST_LSN, "done");
            }
        }
        let mut losers = vec![false; transactions + 1];
        let mut names = Vec::new();
        for txn in 1..=transactions {
            losers[txn] = seen[txn] && !committed[txn];
            if losers[txn] {
                names.push(format!("T{txn}"));
            }
        }
        for txn in 1..=transactions {
            if losers[txn] {
                table.mark(txn - 1, LAST_LSN, "rejected");
            }
        }
        if names.len() == 1 {
            self.t.note(format!("Analysis: {} never committed, so its changes must be rolled back", names[0]));
        } else if !names.is_empty() {
            self.t
                .note(format!("Analysis: {} never committed, so their changes must be rolled back", names.join(", ")));
        } else {
            self.t.note("Analysis: every transaction in the log committed, so nothing will be rolled back");
        }
        losers
    }

    /// Repeat history: reapply every logged change, by winners and losers alike, unless the page on disk
    /// already has it, which its page LSN tells.
    fn redo(&mut self) {
        for p in 0..self.pages {
            let value = self.disk.get(p, VALUE);
            let page_lsn = self.disk.get(p, PAGE_LSN);
            self.buffer.set(p, VALUE, value);
            self.buffer.set(p, PAGE_LSN, page_lsn);
        }
        for lsn in 1..=self.flushed {
            if self.kind[lsn as usize] == Kind::Commit {
                continue;
            }
            let page = self.log.get(lsn - 1, PAGE);
            let page_lsn = self.buffer.get(page - 1, PAGE_LSN);
            if page_lsn >= lsn {
                self.log.mark(lsn - 1, TXN, "visited");
                self.t.note(format!(
                    "Page {page} has page LSN {page_lsn}: the change of LSN {lsn} reached disk before the crash, so redo skips it"
                ));
                continue;
            }
            let after = self.log.get(lsn - 1, AFTER);
            self.buffer.set(page - 1, VALUE, after);
            self.buffer.set(page - 1, PAGE_LSN, lsn);
            self.buffer.mark(page - 1, VALUE, "frontier");
            self.log.mark(lsn - 1, TXN, "path");
        }
    }

    /// Roll back the losers' changes, newest first, logging each as a compensation record.
    fn undo(&mut self, losers: &[bool]) {
        for lsn in (1..=self.flushed).rev() {
            if self.kind[lsn as usize] != Kind::Update {
                continue;
            }
            let txn = self.log.get(lsn - 1, TXN);
            if !losers[txn as usize] {
                continue;
            }
            let page = self.log.get(lsn - 1, PAGE);
            let before = self.log.get(lsn - 1, BEFORE);
            let clr = self.append(Kind::Compensation, txn, page, 0, before);
            self.buffer.set(page - 1, VALUE, before);
            self.buffer.set(page - 1, PAGE_LSN, clr);
            self.buffer.mark(page - 1, VALUE, "frontier");
            self.log.mark(lsn - 1, TXN, "rejected");
            self.t.note(format!(
                "Undo LSN {lsn}: page {page} gets back {before}, and LSN {clr} records that, so a crash during recovery never undoes it twice"
            ));
        }
        if self.next_lsn - 1 > self.flushed {
            self.flush(self.next_lsn - 1);
        }
    }

    /// Add a record to the log tail in memory and return its LSN. A commit has no page, and a compensation
    /// record no before value.
    fn append(&mut self, kind: Kind, txn: i64, page: i64, before: i64, after: i64) -> i64 {
        let lsn = self.next_lsn;
        self.next_lsn += 1;
        self.kind[lsn as usize] = kind;
        if lsn > self.log.rows() as i64 {
            self.log.add_labelled_row(&format!("LSN {lsn}")); // a slot freed by a crash is reused
        }
        self.log.set(lsn - 1, TXN, txn);
        if kind != Kind::Commit {
            self.log.set(lsn - 1, PAGE, page);
            if kind == Kind::Update {
                self.log.set(lsn - 1, BEFORE, before);
            }
            self.log.set(lsn - 1, AFTER, after);
        }
        self.log.mark(lsn - 1, TXN, "frontier");
        lsn
    }

    /// Write the log tail to disk, up to and including LSN `upto`.
    fn flush(&mut self, upto: i64) {
        for lsn in self.flushed + 1..=upto {
            self.log.mark(lsn - 1, TXN, flushed_mark(self.kind[lsn as usize]));
        }
        self.flushed = upto;
        self.t.set("flushed to LSN", self.flushed);
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Not on disk");
    t.legend("done", "Committed");
    t.legend("path", "Redone");
    t.legend("visited", "Already on disk");
    t.legend("rejected", "Rolled back");
    t.legend("target", "Compensation");
    // Run the operations, crash, and recover. An operation is ["update", T, page, value], ["commit", T]
    // or ["write", page] (the buffer manager writes a page to disk); transactions and pages are numbered
    // from 1. The log has room for log_size records.
    let mut db = Database::new(t, &input["values"].as_i64_vec(), input["log_size"].as_i64());
    for op in input["ops"].as_array() {
        let kind = op[0].as_str();
        let first = op[1].as_i64();
        if kind == "update" {
            db.update(first, op[2].as_i64(), op[3].as_i64());
        } else if kind == "commit" {
            db.commit(first);
        } else {
            db.write_page(first);
        }
    }
    db.crash();
    let losers = db.analysis(input["transactions"].as_usize());
    db.redo();
    db.undo(&losers);
    t.note("Recovery is complete: the pages hold every committed change and nothing else");
}
