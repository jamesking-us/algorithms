//! Log-structured merge tree: writes go to a small table in memory (the memtable). When it is full
//! it is written out, sorted, as a new run (an SSTable) in level 0. When a level has too much in it,
//! its runs are merged into the level below, keeping only the newest version of each key. A lookup
//! searches the memtable, then the runs from newest to oldest, and stops at the first match.

use algoviz::prelude::*;

const FILES: usize = 5; // slots for sorted runs: enough for two runs in level 0, the levels below, and a merge's output
const LEVELS: usize = 3; // level 2 is the bottom

/// A key and its value; no value is a tombstone, which records that the key was deleted.
#[derive(Clone, Copy)]
struct Entry {
    key: i64,
    value: Option<i64>,
}

fn table_names() -> Vec<String> {
    let mut names = vec!["mem".to_string()];
    for k in 1..=FILES {
        names.push(format!("sst {k}"));
    }
    names
}

struct LsmTree {
    t: Tracer,
    capacity: usize, // entries the memtable holds before it is flushed
    l0_runs: usize,  // runs level 0 may hold before it is merged into level 1
    l1_size: usize,  // entries level 1 may hold before it is merged into level 2
    tables: TracedBuckets,
    entries: Vec<Vec<Entry>>, // what each table holds, in the order shown
    levels: Vec<Vec<usize>>,  // the tables of each level, newest first
    unused: Vec<usize>,
}

impl LsmTree {
    fn new(t: &Tracer, capacity: usize, l0_runs: usize, l1_size: usize) -> LsmTree {
        LsmTree {
            t: t.clone(),
            capacity,
            l0_runs,
            l1_size,
            tables: t.labelled_buckets("tables", 1 + FILES, &table_names()),
            entries: vec![Vec::new(); 1 + FILES],
            levels: vec![Vec::new(); LEVELS],
            unused: (1..=FILES).collect(),
        }
    }

    /// Put a key, or with no value delete it, by writing to the memtable.
    fn write(&mut self, key: i64, value: Option<i64>) {
        for i in 0..self.entries[0].len() {
            if self.tables.key(0, i) == key {
                if let Some(v) = value
                    && self.entries[0][i].value.is_some()
                {
                    self.tables.set_value(0, i, v);
                    self.entries[0][i].value = value;
                    return;
                }
                self.tables.remove(0, i); // a tombstone replaces a value, or a value a tombstone
                self.entries[0].remove(i);
                break;
            }
        }
        self.add(0, Entry { key, value });
        if self.entries[0].len() == self.capacity {
            self.flush();
        }
    }

    /// The newest value of a key, or nothing if it was deleted or never written.
    fn get(&mut self, key: i64) -> Option<i64> {
        self.t.set("looking up", key);
        self.t.set("runs searched", 0);
        for i in 0..self.entries[0].len() {
            if self.tables.key(0, i) == key {
                return self.answer(key, self.entries[0][i].value, "memtable");
            }
        }
        let mut searched = 0;
        for level in 0..LEVELS {
            for &run in &self.levels[level] {
                self.tables.probe(run);
                searched += 1;
                self.t.set("runs searched", searched);
                let mut lo: i64 = 0;
                let mut hi = self.entries[run].len() as i64 - 1;
                while lo <= hi {
                    let mid = (lo + hi) / 2;
                    let found = self.tables.key(run, mid);
                    if found == key {
                        return self.answer(key, self.entries[run][mid as usize].value, &format!("sst {run}"));
                    }
                    if found < key {
                        lo = mid + 1;
                    } else {
                        hi = mid - 1;
                    }
                }
            }
        }
        self.t.set("result", "not found");
        None
    }

    /// Which tables make up each level, newest first: what a lookup reads to know where to search.
    fn show_levels(&self) {
        let mut shown = String::new();
        for level in 0..LEVELS {
            let runs: Vec<String> = self.levels[level].iter().map(|run| format!("sst {run}")).collect();
            if level > 0 {
                shown += "  ";
            }
            shown += &format!("L{level}: {}", if runs.is_empty() { "-".to_string() } else { runs.join(", ") });
        }
        self.t.set("levels", shown);
    }

    fn add(&mut self, table: usize, entry: Entry) {
        match entry.value {
            Some(value) => self.tables.put_value(table, entry.key, value),
            None => self.tables.put_labelled(table, entry.key, &format!("{}: del", entry.key)),
        }
        self.entries[table].push(entry);
    }

    fn take(&mut self, table: usize, i: usize) -> Entry {
        self.tables.remove(table, i);
        self.entries[table].remove(i)
    }

    /// Write the full memtable out, in key order, as the newest run of level 0.
    fn flush(&mut self) {
        self.t.note("The memtable is full: write it out in key order as a new run in level 0");
        if self.levels[0].len() == self.l0_runs {
            self.t.note(format!("Level 0 already holds {} runs: first merge them into level 1", self.l0_runs));
            self.compact(0);
        }
        let run = self.unused.remove(0);
        while !self.entries[0].is_empty() {
            let memtable = &self.entries[0];
            let mut smallest = 0;
            for i in 1..memtable.len() {
                if memtable[i].key < memtable[smallest].key {
                    smallest = i;
                }
            }
            let entry = self.take(0, smallest);
            self.add(run, entry);
        }
        self.levels[0].insert(0, run);
        self.show_levels();
    }

    /// Merge every run of `level` with the run of the level below into one new run there.
    fn compact(&mut self, level: usize) {
        let mut inputs = self.levels[level].clone(); // newest first
        inputs.extend_from_slice(&self.levels[level + 1]);
        let mut bottom = true;
        for deeper in level + 2..LEVELS {
            bottom = bottom && self.levels[deeper].is_empty();
        }
        let out = self.unused.remove(0);
        self.t.enter("compact", &[("level", level.into())]);
        self.merge(&inputs, out, bottom);
        self.t.exit();
        self.unused.extend_from_slice(&inputs);
        self.unused.sort();
        self.levels[level].clear();
        self.levels[level + 1] = vec![out];
        self.show_levels();
        let size = self.entries[out].len();
        if level + 1 == 1 && size > self.l1_size {
            self.t.note(format!("Level 1 holds {size} entries, more than {}: merge it into level 2", self.l1_size));
            self.compact(1);
        }
    }

    /// A k-way merge of sorted runs, newest first. For a key in several runs only the newest
    /// version is kept. At the bottom level nothing older remains, so tombstones go too.
    fn merge(&mut self, inputs: &[usize], out: usize, bottom: bool) {
        while inputs.iter().any(|&run| !self.entries[run].is_empty()) {
            let mut heads: Vec<Option<i64>> = Vec::new();
            let mut best: Option<usize> = None;
            for j in 0..inputs.len() {
                let run = inputs[j];
                if self.entries[run].is_empty() {
                    heads.push(None);
                    continue;
                }
                let key = self.tables.key(run, 0);
                heads.push(Some(key));
                if best.is_none_or(|b| Some(key) < heads[b]) {
                    best = Some(j); // on a tie the earlier, newer run wins
                }
            }
            let best = best.unwrap();
            let entry = self.take(inputs[best], 0);
            for j in best + 1..inputs.len() {
                if heads[j] == Some(entry.key) {
                    self.take(inputs[j], 0); // an older version of the same key: superseded
                }
            }
            if entry.value.is_some() || !bottom {
                self.add(out, entry);
            } else {
                self.t
                    .note(format!("The tombstone for {} has nothing older below it left to hide: drop it", entry.key));
            }
        }
    }

    /// The first match is the newest version: report it and search no further.
    fn answer(&self, key: i64, value: Option<i64>, place: &str) -> Option<i64> {
        match value {
            None => {
                self.t.set("result", format!("deleted, in {place}"));
                self.t.note(format!("A tombstone for {key} in {place}: the key is deleted, whatever older runs hold"));
            }
            Some(v) => self.t.set("result", format!("{v}, in {place}")),
        }
        value
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut tree =
        LsmTree::new(t, input["memtable"].as_usize(), input["level0_runs"].as_usize(), input["level1_size"].as_usize());
    tree.show_levels();
    for step in input["operations"].as_array() {
        let kind = step[0].as_str();
        let key = step[1].as_i64();
        if kind == "put" {
            tree.write(key, Some(step[2].as_i64()));
        } else if kind == "delete" {
            tree.write(key, None);
        } else if kind == "get" {
            tree.get(key);
        }
    }
}
