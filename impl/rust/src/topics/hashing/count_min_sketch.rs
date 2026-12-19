//! A Count-Min sketch: a small table of counters that says how often each item of a stream
//! has occurred, never too low and seldom much too high, without storing the items.

use std::collections::HashMap;

use algoviz::prelude::*;

const PRIME: i64 = 2_147_483_647; // 2^31 - 1
// Row r hashes with ((A[r] * code + B[r]) mod PRIME) mod columns: a different function for each row.
const A: [i64; 4] = [742_938_285, 950_706_376, 1_226_874_159, 62_089_911];
const B: [i64; 4] = [11, 23, 37, 59];

/// A number computed from every letter of the word, in order.
fn code_of(word: &str) -> i64 {
    let mut h: i64 = 0;
    for &letter in word.as_bytes() {
        h = (h * 31 + letter as i64) & 0x7FFF_FFFF; // keep 31 bits: the same in every language
    }
    h
}

/// Counts of the items of a stream, in `rows` rows of `columns` counters. At most four rows.
struct CountMinSketch {
    t: Tracer,
    rows: usize,
    columns: i64,
    counters: TracedGrid,
    touched: Vec<i64>, // the columns marked for the last item, one in each row
}

impl CountMinSketch {
    fn new(t: &Tracer, rows: usize, columns: usize) -> CountMinSketch {
        let row_names: Vec<String> = (0..rows).map(|row| format!("h{}", row + 1)).collect();
        let column_names: Vec<String> = (0..columns).map(|column| column.to_string()).collect();
        // an empty cell is a counter at zero
        let counters = t.table("counters", &row_names, &column_names);
        CountMinSketch { t: t.clone(), rows, columns: columns as i64, counters, touched: Vec::new() }
    }

    /// The hash function of a row: which of the row's counters belongs to the word.
    fn column(&self, row: usize, word: &str) -> i64 {
        ((A[row] * code_of(word) + B[row]) % PRIME) % self.columns
    }

    /// Count one more occurrence of the word: add one to its counter in every row.
    fn add(&mut self, word: &str) {
        let columns = self.locate(word);
        for (row, &column) in columns.iter().enumerate() {
            let count = self.counters.value(row, column) + 1;
            self.counters.set(row, column, count);
        }
    }

    /// How often the word was added: the smallest of its counters. Never less than the truth.
    fn estimate(&mut self, word: &str) -> i64 {
        let columns = self.locate(word);
        let mut smallest = self.counters.get(0, columns[0]);
        let mut seen = smallest.to_string();
        for (row, &column) in columns.iter().enumerate().skip(1) {
            let count = self.counters.get(row, column);
            seen += &format!(", {count}");
            if count < smallest {
                smallest = count;
            }
        }
        self.t.set("estimate", format!("min({seen}) = {smallest}"));
        smallest
    }

    /// Hash the word once for each row and mark its counter in every row.
    fn locate(&mut self, word: &str) -> Vec<i64> {
        for (row, &column) in self.touched.iter().enumerate() {
            self.counters.mark(row, column, "idle");
        }
        self.touched = (0..self.rows).map(|row| self.column(row, word)).collect();
        let listed: Vec<String> = self.touched.iter().map(|column| column.to_string()).collect();
        self.t.set("hash", format!("{word}: columns {}", listed.join(", ")));
        for (row, &column) in self.touched.iter().enumerate() {
            self.counters.mark(row, column, "active");
        }
        self.touched.clone()
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut sketch = CountMinSketch::new(t, input["rows"].as_usize(), input["columns"].as_usize());
    let mut truth: HashMap<String, i64> = HashMap::new(); // the exact counts, which the sketch exists to avoid storing
    for operation in input["operations"].as_array() {
        let word = operation[1].as_str();
        match operation[0].as_str() {
            "add" => {
                sketch.add(word);
                *truth.entry(word.to_string()).or_insert(0) += 1;
            }
            "estimate" => {
                let estimate = sketch.estimate(word);
                let count = truth.get(word).copied().unwrap_or(0);
                let report = format!("{word}: the estimate is {estimate} and the true count is {count}");
                if estimate == count {
                    t.note(format!("{report}: exact"));
                } else {
                    t.note(format!("{report}: {} too high", estimate - count));
                }
            }
            _ => {}
        }
    }
}
