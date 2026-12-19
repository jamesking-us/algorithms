//! Bitset: a set of small integers kept as the bits of a few machine words. Adding, removing and
//! testing touch one bit; union, intersection and difference combine a whole word at a time.

use algoviz::prelude::*;

const WORD: i64 = 8; // bits per word: 64 on a real machine, 8 here so that every bit fits on screen
const VALUE: i64 = WORD; // the table's last column holds each word as a number
const NAMES: [&str; 3] = ["A", "B", "C"];

/// Three sets of the integers 0 to universe-1: A, B and C, the result of combining A and B.
///
/// Each set is `words` rows of the table, one per word. Element x lives in word x / WORD, at bit
/// x % WORD; the row shows the word's bits, the highest on the left, and then the word as a number.
struct Bitsets {
    t: Tracer,
    words: i64,
    table: TracedGrid,
    marked: Vec<(i64, i64)>,
}

impl Bitsets {
    fn new(t: &Tracer, universe: i64, a: &[i64], b: &[i64]) -> Bitsets {
        let words = (universe + WORD - 1) / WORD;
        let table = t.grid("bits", &spec(words, a, b));
        Bitsets { t: t.clone(), words, table, marked: Vec::new() }
    }

    /// Set bit x % WORD of word x / WORD.
    fn add(&mut self, s: i64, x: i64) {
        let row = row_of(self.words, s, x / WORD);
        let word = self.table.get(row, VALUE);
        self.store(row, word | (1 << (x % WORD)));
        self.mark(row, x % WORD, "active");
    }

    /// Clear bit x % WORD of word x / WORD: AND with a mask that has every other bit set.
    fn remove(&mut self, s: i64, x: i64) {
        let row = row_of(self.words, s, x / WORD);
        let word = self.table.get(row, VALUE);
        self.store(row, word & !(1 << (x % WORD)));
        self.mark(row, x % WORD, "active");
    }

    /// Test bit x % WORD of word x / WORD.
    fn contains(&mut self, s: i64, x: i64) -> bool {
        let row = row_of(self.words, s, x / WORD);
        let word = self.table.get(row, VALUE);
        let found = ((word >> (x % WORD)) & 1) == 1;
        self.mark(row, x % WORD, if found { "path" } else { "rejected" });
        found
    }

    /// C = A | B, A & B or A & ~B, one word at a time: a single instruction covers WORD elements.
    fn combine(&mut self, operation: &str) {
        for w in 0..self.words {
            let a = self.table.get(row_of(self.words, 0, w), VALUE);
            let b = self.table.get(row_of(self.words, 1, w), VALUE);
            let word = match operation {
                "union" => a | b,
                "intersection" => a & b,
                _ => a & !b,
            };
            self.store(row_of(self.words, 2, w), word);
        }
    }

    /// The number of elements: in each word, clear the lowest set bit until none is left.
    fn count(&mut self, s: i64) -> i64 {
        let mut total = 0;
        for w in 0..self.words {
            let row = row_of(self.words, s, w);
            let mut word = self.table.get(row, VALUE);
            while word != 0 {
                let bit = word.trailing_zeros() as i64; // the number of zeros below the lowest set bit
                self.mark(row, bit, "done");
                word &= word - 1; // subtracting 1 turns the lowest set bit off and the zeros below it on
                total += 1;
                self.t.set("count", total);
            }
        }
        total
    }

    fn clear_marks(&mut self) {
        for &(row, column) in &self.marked {
            self.table.mark(row, column, "idle");
        }
        self.marked.clear();
    }

    /// Write a word back, and show each bit that changed.
    fn store(&mut self, row: i64, word: i64) {
        let old = self.table.value(row, VALUE);
        self.table.set(row, VALUE, word);
        for bit in 0..WORD {
            let mask = 1 << bit;
            if (old & mask) != (word & mask) {
                if (word & mask) != 0 {
                    self.table.set(row, column(bit), 1);
                } else {
                    self.table.clear(row, column(bit));
                }
            }
        }
    }

    fn mark(&mut self, row: i64, bit: i64, state: &str) {
        self.table.mark(row, column(bit), state);
        self.marked.push((row, column(bit)));
    }
}

fn row_of(words: i64, s: i64, w: i64) -> i64 {
    s * words + w
}

fn column(bit: i64) -> i64 {
    WORD - 1 - bit
}

/// The table as it starts: A and B from their members, C empty.
fn spec(words: i64, a: &[i64], b: &[i64]) -> Json {
    let mut values = vec![0i64; (3 * words) as usize];
    for &x in a {
        values[row_of(words, 0, x / WORD) as usize] |= 1 << (x % WORD);
    }
    for &x in b {
        values[row_of(words, 1, x / WORD) as usize] |= 1 << (x % WORD);
    }
    let rows_json: Vec<Json> = values
        .iter()
        .map(|&word| {
            let mut cells: Vec<Json> = (0..WORD)
                .rev()
                .map(|bit| if ((word >> bit) & 1) != 0 { Json::Int(1) } else { Json::Null }) // a 0 bit is shown as an empty cell
                .collect();
            cells.push(Json::Int(word));
            Json::Array(cells)
        })
        .collect();
    let mut rows: Vec<String> = Vec::new();
    for name in NAMES {
        for w in 0..words {
            rows.push(format!("{name} word {w}"));
        }
    }
    let mut columns: Vec<String> = (0..WORD).rev().map(|bit| bit.to_string()).collect();
    columns.push("value".to_string());
    Json::object(vec![("values", Json::Array(rows_json)), ("row_labels", rows.into()), ("col_labels", columns.into())])
}

fn index_of(name: &str) -> i64 {
    NAMES.iter().position(|&n| n == name).map_or(-1, |s| s as i64)
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "Changed");
    t.legend("path", "Present");
    t.legend("rejected", "Absent");
    t.legend("done", "Counted");
    let mut sets = Bitsets::new(t, input["universe"].as_i64(), &input["a"].as_i64_vec(), &input["b"].as_i64_vec());
    for operation in input["operations"].as_array() {
        sets.clear_marks();
        let name = operation[0].as_str();
        if name == "union" || name == "intersection" || name == "difference" {
            let symbol = match name {
                "union" => "A | B",
                "intersection" => "A & B",
                _ => "A & ~B",
            };
            t.note(format!("C = {symbol}: {} word operations", sets.words));
            sets.combine(name);
            continue;
        }
        let set_name = operation[1].as_str();
        let s = index_of(set_name);
        if name == "add" {
            sets.add(s, operation[2].as_i64());
        } else if name == "remove" {
            sets.remove(s, operation[2].as_i64());
        } else if name == "contains" {
            let x = operation[2].as_i64();
            let found = sets.contains(s, x);
            t.note(format!("{x} is {}in {set_name}", if found { "" } else { "not " }));
        } else {
            let total = sets.count(s);
            t.note(format!("{set_name} has {total} elements"));
        }
    }
}
