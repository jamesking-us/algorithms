//! A Fenwick tree (binary indexed tree): prefix sums and point updates in O(log n), in one plain array.

use algoviz::prelude::*;

/// i written in binary, with leading zeros up to `digits` digits.
fn binary(i: i64, digits: i64) -> String {
    let mut text = String::new();
    for bit in (0..digits).rev() {
        text.push(if (i >> bit) & 1 != 0 { '1' } else { '0' });
    }
    text
}

/// Prefix sums over values[1..n], with point updates. Index 0 is not used.
///
/// tree[i] holds the sum of a block of values that ends at i. The block is as long as the
/// lowest set bit of i is worth, `i & -i`: tree[6] covers values[5..6], tree[8] covers values[1..8].
struct FenwickTree {
    t: Tracer,
    n: i64,
    digits: i64,
    values: TracedArray,
    tree: TracedArray,
    marked: Vec<i64>, // tree cells the last operation marked
    query_shown: bool,
}

impl FenwickTree {
    fn new(t: &Tracer, values: &[i64]) -> FenwickTree {
        let n = values.len() as i64;
        let mut tree = FenwickTree {
            t: t.clone(),
            n,
            digits: digits_for(n),
            values: t.array("values", one_based(values)),
            tree: t.array("tree", vec![0; values.len() + 1]),
            marked: Vec::new(),
            query_shown: false,
        };
        tree.values.mark(0, "rejected");
        tree.tree.mark(0, "rejected");
        tree.build();
        tree
    }

    /// The sum of values[1..i].
    fn prefix_sum(&mut self, i: i64) -> i64 {
        self.clear_marks();
        self.values.range("query", 1, i);
        self.query_shown = true;
        let total = self.prefix(i, "path");
        self.t.set("sum", total);
        total
    }

    /// The sum of values[lo..hi]: the prefix sum up to hi, less the prefix sum up to lo - 1.
    fn range_sum(&mut self, lo: i64, hi: i64) -> i64 {
        self.clear_marks();
        self.values.range("query", lo, hi);
        self.query_shown = true;
        let upper = self.prefix(hi, "path");
        let lower = self.prefix(lo - 1, "rejected");
        self.t.set("sum", format!("{upper} - {lower} = {}", upper - lower));
        upper - lower
    }

    /// Add delta to values[i], and to every tree cell whose block contains i.
    fn add(&mut self, mut i: i64, delta: i64) {
        self.clear_marks();
        if self.query_shown {
            self.values.range("query", 0, -1);
            self.query_shown = false;
        }
        let value = self.values.get(i);
        self.values.set(i, value + delta);
        while i <= self.n {
            self.show_block(i);
            let cell = self.tree.get(i);
            self.tree.set(i, cell + delta);
            self.mark(i, "active");
            i += i & -i; // add the lowest set bit: the next longer block that contains this one
        }
    }

    /// Start every cell with its own value, then add each finished cell into the next cell that covers it.
    fn build(&mut self) {
        self.t.note("Build: every cell starts with its own value");
        for i in 1..=self.n {
            let value = self.values.get(i);
            self.tree.set(i, value);
        }
        self.t.note("Then each cell, in order, is added into the next longer block that contains it");
        for i in 1..=self.n {
            self.show_block(i);
            let parent = i + (i & -i);
            if parent <= self.n {
                let block_sum = self.tree.get(i);
                let cell = self.tree.get(parent);
                self.tree.set(parent, cell + block_sum);
            }
        }
    }

    /// Add up the blocks that tile values[1..i], from the one ending at i back to the start.
    fn prefix(&mut self, mut i: i64, state: &str) -> i64 {
        let mut total = 0;
        while i > 0 {
            self.show_block(i);
            total += self.tree.get(i);
            self.mark(i, state);
            i -= i & -i; // drop the lowest set bit: the block that ends where this one begins
        }
        total
    }

    /// Show i in binary and the block of values that tree[i] covers.
    fn show_block(&self, i: i64) {
        let low = i & -i;
        self.t.set("i", format!("{i} (binary {}), lowest set bit {low}", binary(i, self.digits)));
        self.values.range("block", i - low + 1, i);
    }

    fn mark(&mut self, i: i64, state: &str) {
        self.tree.mark(i, state);
        self.marked.push(i);
    }

    /// Remove the marks the previous operation left on the tree.
    fn clear_marks(&mut self) {
        for &i in &self.marked {
            self.tree.mark(i, "idle");
        }
        self.marked.clear();
    }
}

/// The number of binary digits needed to write any index up to n.
fn digits_for(n: i64) -> i64 {
    let mut digits = 1;
    while (1 << digits) <= n {
        digits += 1;
    }
    digits
}

/// The values moved up one place, so that the first one is at index 1.
fn one_based(values: &[i64]) -> Vec<i64> {
    let mut shifted = vec![0];
    shifted.extend_from_slice(values);
    shifted
}

fn apply(tree: &mut FenwickTree, operation: &Json) {
    match operation[0].as_str() {
        "prefix_sum" => {
            tree.prefix_sum(operation[1].as_i64());
        }
        "range_sum" => {
            tree.range_sum(operation[1].as_i64(), operation[2].as_i64());
        }
        "add" => tree.add(operation[1].as_i64(), operation[2].as_i64()),
        _ => {}
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut tree = FenwickTree::new(t, &input["values"].as_i64_vec());
    for operation in input["operations"].as_array() {
        apply(&mut tree, operation);
    }
}
