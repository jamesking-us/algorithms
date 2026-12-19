//! Square-root decomposition: cut an array into blocks of about sqrt(n) values and keep each block's sum, so that a range sum reads O(sqrt n) numbers.

use algoviz::prelude::*;

/// Range sums with point updates over blocks of `size` values.
///
/// Block k covers values[k * size .. (k + 1) * size - 1] (the last block may be shorter) and
/// blocks[k] is their sum. `size` is the smallest number whose square is at least n.
struct SqrtDecomposition {
    t: Tracer,
    n: i64,
    size: i64,
    count: i64,
    values: TracedArray,
    blocks: TracedArray,
    marked: Vec<i64>, // blocks the last operation marked
}

impl SqrtDecomposition {
    fn new(t: &Tracer, values: Vec<i64>) -> SqrtDecomposition {
        let n = values.len() as i64;
        let size = block_size(n);
        let count = (n + size - 1) / size;
        let values = t.array("values", values);
        let blocks = t.array("blocks", vec![0; count as usize]);
        let mut decomposition = SqrtDecomposition { t: t.clone(), n, size, count, values, blocks, marked: Vec::new() };
        decomposition.t.set("block size", size);
        decomposition.build();
        decomposition
    }

    /// The sum of values[lo..hi], both ends included.
    fn range_sum(&mut self, lo: i64, hi: i64) -> i64 {
        self.clear_marks();
        self.values.range("query", lo, hi);
        let first = lo / self.size;
        let last = hi / self.size;
        let mut total = 0;
        if first == last {
            self.t.note("Both ends are in one block: add up the values one by one");
            total += self.add_values(first, lo, hi);
        } else {
            total += self.add_values(first, lo, self.block(first).1);
            for k in first + 1..last {
                self.mark(k, "path"); // a whole block inside the query: its sum is used as it is
                let (lo_k, hi_k) = self.block(k);
                self.values.range("block", lo_k, hi_k);
                total += self.blocks.get(k);
            }
            total += self.add_values(last, self.block(last).0, hi);
        }
        self.values.range("block", 0, -1);
        self.t.set("sum", total);
        total
    }

    /// Set values[index]: its block's sum changes by the difference.
    fn update(&mut self, index: i64, value: i64) {
        self.clear_marks();
        self.values.range("query", 0, -1);
        let old = self.values.get(index);
        self.values.set(index, value);
        let k = index / self.size;
        self.mark(k, "active");
        let block_sum = self.blocks.get(k);
        self.blocks.set(k, block_sum + value - old);
    }

    /// Each block's sum, one block at a time.
    fn build(&mut self) {
        self.t.note(format!("Cut {} values into blocks of {}, and add up each block", self.n, self.size));
        for k in 0..self.count {
            let (lo, hi) = self.block(k);
            self.values.range("block", lo, hi);
            let mut total = 0;
            for i in lo..=hi {
                total += self.values.get(i);
            }
            self.blocks.set(k, total);
        }
        self.values.range("block", 0, -1);
    }

    /// The first and last positions of block k.
    fn block(&self, k: i64) -> (i64, i64) {
        (k * self.size, ((k + 1) * self.size).min(self.n) - 1)
    }

    /// Part of block k is in the query: add up just those values.
    fn add_values(&mut self, k: i64, lo: i64, hi: i64) -> i64 {
        self.mark(k, "active");
        self.values.range("block", lo, hi);
        let mut total = 0;
        for i in lo..=hi {
            total += self.values.get(i);
        }
        total
    }

    fn mark(&mut self, k: i64, state: &str) {
        self.blocks.mark(k, state);
        self.marked.push(k);
    }

    fn clear_marks(&mut self) {
        for &k in &self.marked {
            self.blocks.mark(k, "idle");
        }
        self.marked.clear();
    }
}

fn block_size(n: i64) -> i64 {
    let mut size = 1;
    while size * size < n {
        size += 1;
    }
    size
}

fn apply(blocks: &mut SqrtDecomposition, operation: &Json) {
    match operation[0].as_str() {
        "range_sum" => {
            blocks.range_sum(operation[1].as_i64(), operation[2].as_i64());
        }
        "update" => blocks.update(operation[1].as_i64(), operation[2].as_i64()),
        _ => {}
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut blocks = SqrtDecomposition::new(t, input["values"].as_i64_vec());
    for operation in input["operations"].as_array() {
        apply(&mut blocks, operation);
    }
}
