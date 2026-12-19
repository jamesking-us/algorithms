//! A CPU cache: memory is read in blocks of a few words, and the cache keeps a few blocks close to the
//! processor. An address splits into a tag, a set index and an offset: the block may only go into the lines of
//! its set, and when they are all taken the line least recently used is replaced. The same addresses run
//! through a direct-mapped cache (one line per set), set-associative caches and a fully associative one, and
//! every miss is classified: compulsory (the block was never read before), capacity (even the fully
//! associative cache had evicted it) or conflict (only the set it maps to was too small).

use std::collections::BTreeSet;

use algoviz::prelude::*;

// columns of the misses table
const HITS: usize = 0;
const COMPULSORY: usize = 1;
const CAPACITY: usize = 2;
const STATES: [&str; 4] = ["done", "frontier", "target", "rejected"]; // how each outcome is marked
// columns of the cache table
const TAG: usize = 0;
const WORDS: usize = 1;
const USED: usize = 2;

struct Access {
    hit: bool,
    line: usize,  // the line that holds the block now
    evicted: i64, // the tag that line held before, -1 if it was empty or the access hit
}

/// `lines` lines of `block` words, grouped into sets of `ways` lines. A block may only go into the set numbered
/// (block number mod sets); within the set a miss replaces the line least recently used.
struct Cache {
    ways: usize,
    sets: i64,
    block: i64,
    tag: Vec<i64>,  // line w of set s is line s * ways + w; -1 while it holds nothing
    used: Vec<i64>, // when each line was last used
}

impl Cache {
    fn new(lines: usize, ways: usize, block: i64) -> Cache {
        Cache { ways, sets: (lines / ways) as i64, block, tag: vec![-1; lines], used: vec![-1; lines] }
    }

    fn tag_of(&self, address: i64) -> i64 {
        address / self.block / self.sets
    }

    fn set_of(&self, address: i64) -> i64 {
        address / self.block % self.sets
    }

    fn offset_of(&self, address: i64) -> i64 {
        address % self.block
    }

    /// Read the word at `address` at time `now`.
    fn access(&mut self, address: i64, now: i64) -> Access {
        let tag = self.tag_of(address);
        let first = self.set_of(address) as usize * self.ways;
        let mut victim = first;
        for line in first..first + self.ways {
            if self.tag[line] == tag {
                self.used[line] = now;
                return Access { hit: true, line, evicted: -1 };
            }
            if self.used[line] < self.used[victim] {
                victim = line; // an empty line has never been used, so it goes first
            }
        }
        let evicted = self.tag[victim];
        self.tag[victim] = tag;
        self.used[victim] = now;
        Access { hit: false, line: victim, evicted }
    }
}

fn line_names(lines: usize, ways: usize) -> Vec<String> {
    let sets = lines / ways;
    let mut names = Vec::new();
    for s in 0..sets {
        for w in 0..ways {
            if ways == 1 {
                names.push(format!("set {s}"));
            } else if sets == 1 {
                names.push(format!("way {w}"));
            } else {
                names.push(format!("set {s} way {w}"));
            }
        }
    }
    names
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Hit");
    t.legend("frontier", "Compulsory miss");
    t.legend("target", "Capacity miss");
    t.legend("rejected", "Conflict miss");
    let block = input["block"].as_i64();
    let lines = input["lines"].as_usize();
    let shown_ways = input["ways"].as_usize();
    let addresses = input["addresses"].as_i64_vec();
    let mut associativity = vec![1usize];
    while *associativity.last().unwrap() < lines {
        associativity.push(associativity.last().unwrap() * 2);
    }
    let mut names = Vec::new();
    let mut caches = Vec::new();
    let mut shown = 0; // the cache drawn line by line
    for (k, &ways) in associativity.iter().enumerate() {
        names.push(if ways == 1 { "direct-mapped".to_string() } else { format!("{ways}-way") });
        caches.push(Cache::new(lines, ways, block));
        if ways == shown_ways {
            shown = k;
        }
    }
    let rows = caches.len();
    let touched: BTreeSet<i64> = addresses.iter().map(|&address| address / block).collect();
    let blocks: Vec<i64> = touched.into_iter().collect(); // the blocks the program touches
    let block_names: Vec<String> = blocks.iter().map(|number| format!("block {number}")).collect();
    let offsets: Vec<String> = (0..block).map(|k| format!("+{k}")).collect();
    let mut memory = t.table("memory", &block_names, &offsets);
    for row in 0..blocks.len() {
        for k in 0..block {
            memory.set(row, k, blocks[row] * block + k);
        }
    }
    let mut table = t.table("cache", &line_names(lines, shown_ways), &["tag", "words", "last use"]);
    let mut counts = t.table("misses", &names, &["hits", "compulsory", "capacity", "conflict"]);
    let mut tally = vec![[0i64; 4]; rows];
    for row in 0..rows {
        for column in 0..4 {
            counts.set(row, column, 0);
        }
    }
    let mut seen = BTreeSet::new(); // blocks read at least once
    let mut explained = [false; 4];
    let count = addresses.len();
    for now in 0..count {
        let address = addresses[now];
        let view = &caches[shown];
        let tag = view.tag_of(address);
        let index = view.set_of(address);
        let offset = view.offset_of(address);
        t.set("address", format!("{address} = tag {tag}, set {index}, offset {offset}"));
        let number = address / block;
        let first_time = seen.insert(number);
        let results: Vec<Access> = caches.iter_mut().map(|cache| cache.access(address, now as i64)).collect();
        let held = results.last().unwrap().hit; // did the fully associative cache, the last, still hold the block?
        let mut kinds = Vec::new();
        for row in 0..rows {
            let kind = if results[row].hit {
                HITS
            } else if first_time {
                COMPULSORY
            } else if !held {
                CAPACITY
            } else {
                3 // conflict
            };
            kinds.push(kind);
            tally[row][kind] += 1;
            counts.set(row, kind, tally[row][kind]);
        }
        let result = &results[shown];
        let kind = kinds[shown];
        let state = STATES[kind];
        if !result.hit {
            table.set(result.line, TAG, tag);
            table.set_text(result.line, WORDS, &format!("{}-{}", number * block, number * block + block - 1));
        }
        table.set(result.line, USED, now);
        table.mark(result.line, TAG, state);
        let block_row = blocks.iter().position(|&b| b == number).unwrap();
        memory.mark(block_row, offset, state);
        if kind != HITS && !explained[kind] {
            explained[kind] = true;
            if kind == COMPULSORY {
                t.note(format!(
                    "Block {number} has never been read: a compulsory miss brings in all {block} words, {} to {}",
                    number * block,
                    number * block + block - 1
                ));
            } else if kind == CAPACITY {
                t.note(format!(
                    "Block {number} was read before and evicted: even a fully associative cache of {lines} lines would have lost it. A capacity miss"
                ));
            } else {
                t.note(format!(
                    "Block {number} was pushed out of set {index} by other blocks that map to it, though a fully associative cache of the same size still holds it: a conflict miss. It replaces tag {}",
                    result.evicted
                ));
            }
        }
    }
    let summary: Vec<String> = (0..rows).map(|row| format!("{} {}", names[row], tally[row][HITS])).collect();
    t.note(format!("Hits out of {count}: {}", summary.join(", ")));
}
