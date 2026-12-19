//! Heavy hitters: find the items that make up a large share of a stream with k counters, whatever
//! the number of different items. Misra-Gries decrements every counter when a new item finds none
//! free; Space-Saving instead hands the smallest counter to the newcomer. Misra-Gries keeps every item seen
//! more than n / (k + 1) times, and Space-Saving every item seen more than n / k times. A Count-Min sketch
//! of the same size is computed for comparison.

use algoviz::prelude::*;

const ITEM: usize = 0; // the columns of the counter tables
const COUNT: usize = 1;
const OVER: usize = 2;
const PRIME: i64 = 2147483647; // 2^31 - 1, for the Count-Min comparison: the hashing of hashing/count-min-sketch
const A: [i64; 2] = [742938285, 950706376];
const B: [i64; 2] = [11, 23];

fn slot_names(k: usize) -> Vec<String> {
    (0..k).map(|slot| (slot + 1).to_string()).collect()
}

/// k counters, each holding an item and a count that is never more than the item's true count.
struct MisraGries {
    t: Tracer,
    table: TracedGrid,
    items: Vec<String>, // "" is a free counter
    counts: Vec<i64>,
    rounds: i64, // how often every counter was decremented: the most any count is too low
}

impl MisraGries {
    fn new(k: usize, t: &Tracer) -> MisraGries {
        MisraGries {
            t: t.clone(),
            table: t.table("Misra-Gries", &slot_names(k), &["item", "count"]),
            items: vec![String::new(); k],
            counts: vec![0; k],
            rounds: 0,
        }
    }

    fn add(&mut self, item: &str) {
        for slot in 0..self.items.len() {
            if self.items[slot] == item {
                self.counts[slot] += 1;
                self.table.set(slot, COUNT, self.counts[slot]);
                return;
            }
        }
        for slot in 0..self.items.len() {
            if self.items[slot].is_empty() {
                self.items[slot] = item.to_string();
                self.counts[slot] = 1;
                self.table.set_text(slot, ITEM, item);
                self.table.set(slot, COUNT, 1);
                return;
            }
        }
        // No counter for it and none free: the item and one occurrence of every counted item cancel out.
        self.rounds += 1;
        self.t.set("decrement rounds", self.rounds);
        for slot in 0..self.items.len() {
            self.counts[slot] -= 1;
            if self.counts[slot] == 0 {
                self.items[slot] = String::new();
                self.table.clear(slot, ITEM);
                self.table.clear(slot, COUNT);
            } else {
                self.table.set(slot, COUNT, self.counts[slot]);
            }
        }
    }

    fn estimate(&self, item: &str) -> i64 {
        for slot in 0..self.items.len() {
            if self.items[slot] == item {
                return self.counts[slot];
            }
        }
        0
    }
}

/// k counters that are never too low: a newcomer takes over the smallest counter and its count.
struct SpaceSaving {
    table: TracedGrid,
    items: Vec<String>,
    counts: Vec<i64>,
    over: Vec<i64>, // how much of the count may belong to the items that held the counter before
}

impl SpaceSaving {
    fn new(k: usize, t: &Tracer) -> SpaceSaving {
        SpaceSaving {
            table: t.table("Space-Saving", &slot_names(k), &["item", "count", "over"]),
            items: vec![String::new(); k],
            counts: vec![0; k],
            over: vec![0; k],
        }
    }

    fn add(&mut self, item: &str) {
        for slot in 0..self.items.len() {
            if self.items[slot] == item {
                self.counts[slot] += 1;
                self.table.set(slot, COUNT, self.counts[slot]);
                return;
            }
        }
        for slot in 0..self.items.len() {
            if self.items[slot].is_empty() {
                self.items[slot] = item.to_string();
                self.counts[slot] = 1;
                self.table.set_text(slot, ITEM, item);
                self.table.set(slot, COUNT, 1);
                self.table.set(slot, OVER, 0);
                return;
            }
        }
        let mut smallest = 0;
        for slot in 1..self.items.len() {
            if self.counts[slot] < self.counts[smallest] {
                smallest = slot;
            }
        }
        // The newcomer may have been seen before, up to that many times, while it held no counter.
        self.items[smallest] = item.to_string();
        self.over[smallest] = self.counts[smallest];
        self.counts[smallest] += 1;
        self.table.set_text(smallest, ITEM, item);
        self.table.set(smallest, COUNT, self.counts[smallest]);
        self.table.set(smallest, OVER, self.over[smallest]);
    }

    /// The item's count, or -1 if it holds no counter (it was seen at most the smallest count times).
    fn estimate(&self, item: &str) -> i64 {
        for slot in 0..self.items.len() {
            if self.items[slot] == item {
                return self.counts[slot];
            }
        }
        -1
    }
}

fn code_of(word: &str) -> i64 {
    let mut h: i64 = 0;
    for letter in word.bytes() {
        h = (h * 31 + letter as i64) & 0x7FFFFFFF;
    }
    h
}

/// A Count-Min sketch of two rows of `width` counters, as much memory as the k items and counts.
fn count_min(stream: &[String], width: i64, item: &str) -> i64 {
    let mut best = stream.len() as i64;
    for row in 0..2 {
        let column = ((A[row] * code_of(item) + B[row]) % PRIME) % width;
        let mut counter = 0;
        for seen in stream {
            if ((A[row] * code_of(seen) + B[row]) % PRIME) % width == column {
                counter += 1;
            }
        }
        best = best.min(counter);
    }
    best
}

pub fn run(input: &Json, t: &Tracer) {
    let k = input["counters"].as_usize();
    let items = input["stream"].as_string_vec();
    t.legend("target", "Heavy");
    let mut stream = t.symbol_queue("stream");
    for item in &items {
        stream.push(item);
    }
    let mut misra_gries = MisraGries::new(k, t);
    let mut space_saving = SpaceSaving::new(k, t);
    let n = items.len();
    t.set("threshold", format!("more than {n}/{}", k + 1));
    while !stream.is_empty() {
        let item = stream.pop();
        misra_gries.add(&item);
        space_saving.add(&item);
    }

    // Compare with the exact counts, which take a counter for every different item.
    let mut distinct: Vec<String> = Vec::new();
    for item in &items {
        if !distinct.contains(item) {
            distinct.push(item.clone());
        }
    }
    let mut compare = t.table("counts", &distinct, &["exact", "Misra-Gries", "Space-Saving", "Count-Min"]);
    let mut heavy: Vec<String> = Vec::new();
    for (row, item) in distinct.iter().enumerate() {
        let exact = items.iter().filter(|seen| *seen == item).count();
        compare.set(row, 0, exact);
        compare.set(row, 1, misra_gries.estimate(item));
        let saved = space_saving.estimate(item);
        if saved >= 0 {
            compare.set(row, 2, saved);
        } else {
            compare.set_text(row, 2, "-");
        }
        compare.set(row, 3, count_min(&items, k as i64, item));
        if exact * (k + 1) > n {
            compare.mark(row, 0, "target");
            heavy.push(format!("{item} ({exact})"));
        }
    }
    let ratio = format!("{n}/{}", k + 1);
    if !heavy.is_empty() {
        t.note(format!("Seen more than {ratio} times, so certain to hold a Misra-Gries counter: {}", heavy.join(", ")));
    } else {
        t.note(format!("No item is seen more than {ratio} times: the counters promise nothing"));
    }
    t.note(format!(
        "Misra-Gries counts are at most {} too low; Space-Saving counts at most 'over' too high",
        misra_gries.rounds
    ));
}
