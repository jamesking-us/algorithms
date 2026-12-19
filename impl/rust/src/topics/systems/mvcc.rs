//! Multiversion concurrency control under snapshot isolation: a write never overwrites a value but adds
//! a new version, stamped with the commit time from which it is valid; the version it replaces is
//! stamped as ending then. A transaction reads the database as of the moment it began, its snapshot, by
//! picking for each key the version whose lifetime contains that moment, so readers never wait for
//! writers. Of two concurrent transactions that write the same key, the first to commit wins and the
//! other aborts. Versions no running transaction can see are garbage, and vacuum frees their slots.

use algoviz::prelude::*;

// the columns of the versions table; an empty end means "still current"
const KEY: usize = 0;
const VALUE: usize = 1;
const BEGIN: usize = 2;
const END: usize = 3;
// the columns of the transactions table; WRITES + k - 1 holds key k
const SNAPSHOT: usize = 0;
const COMMIT: usize = 1;
const WRITES: usize = 2;

/// What a transaction is doing.
#[derive(Clone, Copy, PartialEq)]
enum Status {
    Waiting,
    Active,
    Committed,
    Aborted,
}

fn numbered(prefix: &str, count: usize) -> Vec<String> {
    (1..=count).map(|k| format!("{prefix}{k}")).collect()
}

fn transaction_columns(keys: usize) -> Vec<String> {
    let mut out = vec!["snapshot".to_string(), "commit".to_string()];
    out.extend(numbered("key ", keys));
    out
}

fn join(numbers: &[i64]) -> String {
    numbers.iter().map(|n| n.to_string()).collect::<Vec<_>>().join(", ")
}

struct Database {
    t: Tracer,
    keys: usize, // keys are numbered from 1
    versions: TracedGrid,
    txns: TracedGrid,
    used: Vec<bool>,
    status: Vec<Status>,
    snapshot: Vec<i64>,
    writes: Vec<Vec<bool>>, // which keys each has written
    clock: i64,             // the time of the last commit
}

impl Database {
    fn new(t: &Tracer, initial: &[i64], slots: usize, transactions: usize) -> Database {
        let keys = initial.len();
        let mut db = Database {
            t: t.clone(),
            keys,
            versions: t.table("versions", &numbered("slot ", slots), &["key", "value", "begin", "end"]),
            txns: t.table("transactions", &numbered("T", transactions), &transaction_columns(keys)),
            used: vec![false; slots],
            status: vec![Status::Waiting; transactions],
            snapshot: vec![0; transactions],
            writes: vec![vec![false; keys]; transactions],
            clock: 0,
        };
        t.set("clock", db.clock);
        for k in 0..keys {
            // the initial data was committed at time 0
            db.add_version(k + 1, initial[k], 0);
        }
        db
    }

    /// The snapshot is the time of the last commit: the transaction sees everything committed by then.
    fn begin(&mut self, txn: usize) {
        self.status[txn] = Status::Active;
        self.snapshot[txn] = self.clock;
        self.txns.set(txn, SNAPSHOT, self.clock);
        self.txns.mark(txn, SNAPSHOT, "frontier");
    }

    /// The value of key as of the transaction's snapshot, or of its own write if it has made one.
    fn read(&mut self, txn: usize, key: usize) -> i64 {
        let name = format!("T{}", txn + 1);
        if self.writes[txn][key - 1] {
            let value = self.txns.get(txn, WRITES + key - 1);
            self.t.note(format!("{name} reads key {key} = {value}: its own write, which no one else can see yet"));
            return value;
        }
        let snap = self.snapshot[txn];
        for slot in 0..self.used.len() {
            if !self.used[slot] || self.versions.get(slot, KEY) != key as i64 {
                continue;
            }
            let begin = self.versions.get(slot, BEGIN);
            let end = self.versions.get(slot, END); // 0 if empty: no end yet
            if begin <= snap && (end == 0 || snap < end) {
                let value = self.versions.get(slot, VALUE);
                self.versions.mark(slot, VALUE, "target");
                let lifetime = if end > 0 { format!("[{begin}, {end})") } else { format!("from {begin} on") };
                self.t.note(format!(
                    "{name} reads key {key} = {value}: the version in slot {}, valid {lifetime}, contains its snapshot time {snap}",
                    slot + 1
                ));
                self.versions.mark(slot, VALUE, "idle");
                return value;
            }
        }
        panic!("every key has a version visible to every snapshot");
    }

    /// Keep the write with the transaction until it commits; no one else can see it.
    fn write(&mut self, txn: usize, key: usize, value: i64) {
        self.writes[txn][key - 1] = true;
        self.txns.set(txn, WRITES + key - 1, value);
    }

    /// First committer wins: if another transaction has committed a newer version of a key this one
    /// wrote since its snapshot, abort. Otherwise end each old version and add the new one, all stamped
    /// with a new commit time. Return whether it committed.
    fn commit(&mut self, txn: usize) -> bool {
        let name = format!("T{}", txn + 1);
        let snap = self.snapshot[txn];
        for k in 0..self.keys {
            if !self.writes[txn][k] {
                continue;
            }
            let newest = self.current(k + 1);
            let begin = self.versions.get(newest, BEGIN);
            if begin > snap {
                self.t.note(format!(
                    "Key {} has a version committed at {begin}, after {name}'s snapshot at {snap}: a concurrent transaction wrote it first, so {name} aborts",
                    k + 1
                ));
                self.finish(txn, Status::Aborted);
                return false;
            }
        }
        let wrote = self.writes[txn].iter().any(|&w| w);
        if wrote {
            self.clock += 1;
            self.t.set("clock", self.clock);
            self.txns.set(txn, COMMIT, self.clock);
            let at = self.clock;
            self.t.note(format!(
                "{name} commits at time {at}: each key it wrote gets a new version from {at} on, and the version it replaces ends at {at}"
            ));
            for k in 0..self.keys {
                if !self.writes[txn][k] {
                    continue;
                }
                let value = self.txns.get(txn, WRITES + k);
                let old = self.current(k + 1);
                self.versions.set(old, END, self.clock);
                self.add_version(k + 1, value, self.clock);
            }
        }
        self.finish(txn, Status::Committed);
        true
    }

    /// Free every old version that no running transaction can see. Later transactions see only current
    /// versions, so an ended version is garbage unless a running snapshot falls in its lifetime. Return
    /// the slots freed.
    fn vacuum(&mut self) -> Vec<i64> {
        let running: Vec<usize> = (0..self.status.len()).filter(|&n| self.status[n] == Status::Active).collect();
        let mut freed = Vec::new();
        for slot in 0..self.used.len() {
            if !self.used[slot] {
                continue;
            }
            let end = self.versions.get(slot, END);
            if end == 0 {
                continue; // current
            }
            let begin = self.versions.get(slot, BEGIN);
            let visible = running.iter().any(|&n| begin <= self.snapshot[n] && self.snapshot[n] < end);
            if visible {
                continue; // someone may still read it
            }
            for column in [KEY, VALUE, BEGIN, END] {
                self.versions.clear(slot, column);
            }
            self.used[slot] = false;
            freed.push(slot as i64 + 1);
        }
        let snapshots: Vec<i64> = running.iter().map(|&n| self.snapshot[n]).collect();
        let plural = if running.len() > 1 { "s" } else { "" };
        let seen = if running.is_empty() {
            "no transaction running".to_string()
        } else {
            format!("snapshot{plural} {} in use", join(&snapshots))
        };
        if freed.len() == 1 {
            self.t.note(format!(
                "Vacuum, with {seen}: slot {} held a version no one can see, and is free again",
                freed[0]
            ));
        } else if !freed.is_empty() {
            self.t.note(format!(
                "Vacuum, with {seen}: slots {} held versions no one can see, and are free again",
                join(&freed)
            ));
        } else {
            self.t.note(format!("Vacuum, with {seen}: every old version may still be read, so nothing is freed"));
        }
        freed
    }

    /// Put a new version in the first free slot. It has no end: it is current.
    fn add_version(&mut self, key: usize, value: i64, begin: i64) {
        let mut slot = 0;
        while self.used[slot] {
            slot += 1;
        }
        self.used[slot] = true;
        self.versions.set(slot, KEY, key);
        self.versions.set(slot, VALUE, value);
        self.versions.set(slot, BEGIN, begin);
    }

    /// The slot of the key's newest committed version, the one with no end.
    fn current(&self, key: usize) -> usize {
        for slot in 0..self.used.len() {
            if !self.used[slot] || self.versions.get(slot, KEY) != key as i64 {
                continue;
            }
            if self.versions.get(slot, END) == 0 {
                return slot;
            }
        }
        panic!("every key has a current version");
    }

    fn finish(&mut self, txn: usize, status: Status) {
        self.status[txn] = status;
        for k in 0..self.keys {
            if self.writes[txn][k] {
                self.txns.clear(txn, WRITES + k);
            }
        }
        self.txns.mark(txn, SNAPSHOT, if status == Status::Committed { "done" } else { "rejected" });
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Running");
    t.legend("done", "Committed");
    t.legend("rejected", "Aborted");
    t.legend("target", "Read");
    // Run the schedule. A step is ["begin", T], ["read", T, key], ["write", T, key, value], ["commit", T]
    // or ["vacuum"]; transactions and keys are numbered from 1.
    let mut db =
        Database::new(t, &input["initial"].as_i64_vec(), input["slots"].as_usize(), input["transactions"].as_usize());
    for step in input["schedule"].as_array() {
        let kind = step[0].as_str();
        if kind == "vacuum" {
            db.vacuum();
            continue;
        }
        let txn = step[1].as_usize() - 1;
        if kind == "begin" {
            db.begin(txn);
        } else if kind == "read" {
            db.read(txn, step[2].as_usize());
        } else if kind == "write" {
            db.write(txn, step[2].as_usize(), step[3].as_i64());
        } else {
            db.commit(txn);
        }
    }
}
