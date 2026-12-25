//! The same values added up twice: once from an array, once from a linked list. Both walks visit every value
//! once, so both are O(n). Memory is read through a small cache that fetches a whole line of neighbouring words at
//! a time and gives up the line least recently used. The array's values are neighbours, so one fetch serves
//! several of them. A list node can be anywhere, and it also holds the address of the next node, so the list may
//! need a fetch for every node. How many depends on where the nodes are, which the input decides.

use std::collections::{BTreeMap, BTreeSet};

use algoviz::prelude::*;

// the first two words of a node; any others are never read here
const VALUE: i64 = 0;
const NEXT: i64 = 1;
const END: i64 = -1; // the next address of the last node
// columns of the cache table
const WORDS: usize = 0;
const USED: usize = 1;

/// The words the walks can read, and a fully associative cache of a few lines of `line` words in front.
struct Memory<'a> {
    t: &'a Tracer,
    contents: BTreeMap<i64, (i64, String)>, // address -> the word as a number, and how to show it
    line: i64,
    numbers: Vec<i64>, // the lines that hold anything
    grid: TracedGrid,
    table: TracedGrid,
    touched: BTreeSet<i64>, // addresses that already have a mark
    explained: BTreeSet<&'static str>,
    held: Vec<i64>, // the line in each slot, -1 while it is empty
    used: Vec<i64>, // the read that last used each slot
    reads: i64,
    hits: i64,
    misses: i64,
}

fn span(number: i64, line: i64) -> String {
    format!("{}-{}", number * line, number * line + line - 1)
}

impl<'a> Memory<'a> {
    fn new(contents: BTreeMap<i64, (i64, String)>, line: i64, capacity: usize, t: &'a Tracer) -> Memory<'a> {
        let mut numbers: Vec<i64> = contents.keys().map(|address| address / line).collect();
        numbers.dedup();
        let spans: Vec<String> = numbers.iter().map(|&number| span(number, line)).collect();
        let offsets: Vec<String> = (0..line).map(|k| format!("+{k}")).collect();
        let mut grid = t.table("memory", &spans, &offsets);
        for (address, (_, text)) in &contents {
            let row = numbers.iter().position(|&n| n == address / line).unwrap();
            grid.set_text(row, address % line, text);
        }
        let slots: Vec<String> = (0..capacity).map(|s| format!("slot {s}")).collect();
        let table = t.table("cache", &slots, &["words", "last use"]);
        Memory {
            t,
            contents,
            line,
            numbers,
            grid,
            table,
            touched: BTreeSet::new(),
            explained: BTreeSet::new(),
            held: vec![-1; capacity],
            used: vec![-1; capacity],
            reads: 0,
            hits: 0,
            misses: 0,
        }
    }

    /// Begin a walk with an empty cache and the counters at zero.
    fn start(&mut self) {
        for slot in 0..self.held.len() {
            if self.held[slot] != -1 {
                self.held[slot] = -1;
                self.used[slot] = -1;
                self.table.clear(slot, WORDS);
                self.table.clear(slot, USED);
                self.table.mark(slot, WORDS, "idle");
            }
        }
        self.reads = 0;
        self.hits = 0;
        self.misses = 0;
        self.t.set("reads", 0);
        self.t.set("hits", 0);
        self.t.set("misses", 0);
    }

    /// Say something the first time it happens.
    fn explain(&mut self, topic: &'static str, text: String) {
        if self.explained.insert(topic) {
            self.t.note(text);
        }
    }

    /// Read one word, through the cache.
    fn read(&mut self, address: i64) -> i64 {
        let number = address / self.line;
        let offset = address % self.line;
        let row = self.numbers.iter().position(|&n| n == number).unwrap();
        self.grid.get(row, offset);
        self.reads += 1;
        self.t.set("reads", self.reads);
        self.touched.insert(address);
        let state;
        let slot;
        if let Some(found) = self.held.iter().position(|&n| n == number) {
            slot = found;
            state = "done";
            self.hits += 1;
            self.t.set("hits", self.hits);
            self.grid.mark(row, offset, state);
            self.explain("hit", format!("Word {address} is already in the cache: a hit, with no trip to memory"));
        } else {
            state = "frontier";
            self.misses += 1;
            self.t.set("misses", self.misses);
            self.grid.mark(row, offset, state);
            let words = span(number, self.line);
            self.explain(
                "miss",
                format!(
                    "Word {address} is not in the cache: a miss. Memory answers with the whole line, words {words}"
                ),
            );
            slot = self.fetch(number, row);
        }
        self.used[slot] = self.reads;
        self.table.set(slot, USED, self.reads);
        self.table.mark(slot, WORDS, state);
        self.contents[&address].0
    }

    /// Bring a line into the slot least recently used. Returns the slot.
    fn fetch(&mut self, number: i64, row: usize) -> usize {
        let mut slot = 0;
        for s in 1..self.used.len() {
            if self.used[s] < self.used[slot] {
                slot = s; // an empty slot has never been used, so it goes first
            }
        }
        let words = span(number, self.line);
        if self.held[slot] != -1 {
            let evicted = span(self.held[slot], self.line);
            self.explain(
                "full",
                format!("The cache is full: words {evicted}, the least recently used, make room for {words}"),
            );
        }
        self.held[slot] = number;
        self.table.set_text(slot, WORDS, &words);
        for k in 0..self.line {
            if self.touched.insert(number * self.line + k) {
                self.grid.mark(row, k, "visited");
            }
        }
        slot
    }
}

/// Element i is at start + i, so the address needs no reading.
fn sum_array(memory: &mut Memory, start: i64, size: i64, chart: &TracedPlot, t: &Tracer) -> i64 {
    let mut total = 0;
    t.set("sum", total);
    for i in 0..size {
        t.set("address", start + i);
        total += memory.read(start + i);
        t.set("sum", total);
        chart.add("array", i + 1, memory.misses);
    }
    total
}

/// Each node must be read to learn where the next one is.
fn sum_list(memory: &mut Memory, head: i64, chart: &TracedPlot, t: &Tracer) -> i64 {
    let mut total = 0;
    t.set("sum", total);
    let mut visited = 0;
    let mut node = head;
    while node != END {
        t.set("address", node);
        total += memory.read(node + VALUE);
        t.set("sum", total);
        node = memory.read(node + NEXT);
        visited += 1;
        chart.add("linked list", visited, memory.misses);
    }
    total
}

/// The array from address 0, and node k of the list at address nodes[k].
fn lay_out(values: &[i64], nodes: &[i64], node_words: i64) -> BTreeMap<i64, (i64, String)> {
    let mut contents = BTreeMap::new();
    for (k, &value) in values.iter().enumerate() {
        let next = match nodes.get(k + 1) {
            Some(&after) => (after, format!("→{after}")),
            None => (END, "end".to_string()),
        };
        contents.insert(k as i64, (value, value.to_string()));
        contents.insert(nodes[k] + VALUE, (value, value.to_string()));
        contents.insert(nodes[k] + NEXT, next);
        for extra in 2..node_words {
            contents.insert(nodes[k] + extra, (0, "other".to_string()));
        }
    }
    contents
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Hit");
    t.legend("frontier", "Miss");
    t.legend("visited", "Came with the line");
    let values = input["values"].as_i64_vec();
    let nodes = input["nodes"].as_i64_vec();
    let node_words = input["node_words"].as_i64();
    let line = input["line"].as_i64();
    let size = values.len() as i64;
    let mut memory = Memory::new(lay_out(&values, &nodes, node_words), line, input["lines"].as_usize(), t);
    let chart = t.plot("misses so far", &["array", "linked list"], "elements visited", "misses");
    chart.add("array", 0, 0);
    chart.add("linked list", 0, 0);
    memory.start();
    t.note(format!(
        "Each row of memory is one line: {line} words that are fetched together, named by their addresses. First the array: {size} values side by side from address 0"
    ));
    let array_sum = sum_array(&mut memory, 0, size, &chart, t);
    let array_reads = memory.reads;
    let array_misses = memory.misses;
    memory.start();
    let unread = if node_words > 2 { ", and the walk does not need the rest" } else { "" };
    t.note(format!(
        "Now the linked list, with the cache empty again: the same {size} values in nodes of {node_words} words. The first word is the value, the second is the address of the next node{unread}. The first node is at {}",
        nodes[0]
    ));
    let list_sum = sum_list(&mut memory, nodes[0], &chart, t);
    t.note(format!(
        "Array: sum {array_sum}, reads {array_reads}, misses {array_misses}. Linked list: sum {list_sum}, reads {}, misses {}",
        memory.reads, memory.misses
    ));
}
