//! A sparse table: the minimum of every block whose length is a power of two, so that the minimum of any range is one comparison of two overlapping blocks.

use algoviz::prelude::*;

fn row_labels(levels: i64) -> Vec<String> {
    (0..levels).map(|k| format!("len {}", 1 << k)).collect()
}

fn column_labels(n: i64) -> Vec<String> {
    (0..n).map(|i| i.to_string()).collect()
}

/// Range-minimum queries over a fixed array of integers, each answered in O(1).
///
/// sparse[k][i] is the minimum of the 2^k values that start at i: values[i .. i + 2^k - 1].
/// log[m] is the largest k with 2^k <= m. A range of length m is covered exactly by two
/// blocks of length 2^log[m]: one that starts at its left end and one that ends at its
/// right end. They may overlap, which does not matter for a minimum.
struct SparseTable {
    t: Tracer,
    n: i64,
    values: TracedArray,
    log: TracedArray,
    levels: i64,
    sparse: TracedGrid,
    marked: Vec<(i64, i64)>, // cells the last query marked
}

impl SparseTable {
    fn new(t: &Tracer, values: Vec<i64>) -> SparseTable {
        let n = values.len() as i64;
        let values = t.array("values", values);
        let mut log = t.array("log", vec![0; (n + 1) as usize]);
        let levels = build_log(t, &mut log, n);
        let sparse = t.table("sparse", &row_labels(levels), &column_labels(n));
        let mut table = SparseTable { t: t.clone(), n, values, log, levels, sparse, marked: Vec::new() };
        t.legend("path", "Block used");
        table.build_table();
        table
    }

    /// The minimum of values[lo..hi], both ends included: two table reads, whatever the length.
    fn range_min(&mut self, lo: i64, hi: i64) -> i64 {
        self.clear_marks();
        let length = hi - lo + 1;
        self.values.range("query", lo, hi);
        let k = self.log.get(length);
        let width = 1 << k;
        self.t.note(format!(
            "Length {length}: log[{length}] = {k}, so two blocks of length {width}, one from {lo} and one ending at {hi}"
        ));
        self.values.range("left", lo, lo + width - 1);
        self.values.range("right", hi - width + 1, hi);
        let left = self.sparse.get(k, lo);
        self.mark(k, lo);
        let right = self.sparse.get(k, hi - width + 1);
        self.mark(k, hi - width + 1);
        let smallest = left.min(right);
        self.t.set("min", smallest);
        smallest
    }

    /// Row 0 is the values. Each block of row k is two neighbouring blocks of row k - 1.
    fn build_table(&mut self) {
        self.t.note("Row len 1: a block of one value is its own minimum");
        for i in 0..self.n {
            let value = self.values.get(i);
            self.sparse.set(0, i, value);
        }
        for k in 1..self.levels {
            let width = 1 << k;
            let half = width / 2;
            self.t.note(format!("Row len {width}: the smaller of two blocks of length {half} from the row above"));
            let mut i = 0;
            while i + width <= self.n {
                self.values.range("block", i, i + width - 1);
                let left = self.sparse.get(k - 1, i);
                let right = self.sparse.get(k - 1, i + half);
                self.sparse.set(k, i, left.min(right));
                i += 1;
            }
        }
        self.values.range("block", 0, -1);
    }

    fn mark(&mut self, k: i64, i: i64) {
        self.sparse.mark(k, i, "path");
        self.marked.push((k, i));
    }

    /// Remove the marks the previous query left on the table.
    fn clear_marks(&mut self) {
        for &(k, i) in &self.marked {
            self.sparse.mark(k, i, "idle");
        }
        self.marked.clear();
    }
}

/// log[1] = 0, and halving a length takes one off its logarithm: log[m] = log[m / 2] + 1.
/// Returns the number of rows the table needs: one for each block length 1, 2, 4, ... up to n.
fn build_log(t: &Tracer, log: &mut TracedArray, n: i64) -> i64 {
    log.mark(0, "rejected"); // no range has length 0
    t.note("The log table: log[m] is the largest k with 2^k <= m");
    for m in 2..=n {
        let half = log.get(m / 2);
        log.set(m, half + 1);
    }
    log.peek(n) + 1
}

pub fn run(input: &Json, t: &Tracer) {
    let mut table = SparseTable::new(t, input["values"].as_i64_vec());
    for query in input["queries"].as_array() {
        table.range_min(query[0].as_i64(), query[1].as_i64());
    }
}
