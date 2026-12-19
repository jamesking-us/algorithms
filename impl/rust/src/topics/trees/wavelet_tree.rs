//! A wavelet tree: one bit per value per level says which half of the alphabet the value is in, and counting bits answers rank and k-th smallest queries on any range in O(log sigma).

use algoviz::prelude::*;

/// 1st, 2nd, 3rd, 4th, ..., 11th, 12th, 13th, ..., 21st.
fn ordinal(k: i64) -> String {
    if k % 100 >= 11 && k % 100 <= 13 {
        return format!("{k}th");
    }
    match k % 10 {
        1 => format!("{k}st"),
        2 => format!("{k}nd"),
        3 => format!("{k}rd"),
        _ => format!("{k}th"),
    }
}

fn row_labels(levels: i64) -> Vec<String> {
    let mut rows = Vec::new();
    for d in 0..levels {
        rows.push(format!("level {d}"));
        rows.push(format!("bits {d}"));
        rows.push(format!("ones {d}"));
    }
    rows.push(format!("level {levels}"));
    rows
}

fn column_labels(n: i64) -> Vec<String> {
    (0..=n).map(|i| i.to_string()).collect()
}

fn level(d: i64) -> i64 {
    3 * d
}

fn bits(d: i64) -> i64 {
    3 * d + 1
}

fn ones(d: i64) -> i64 {
    3 * d + 2
}

/// A wavelet tree over values in 0..sigma-1, sigma a power of two, stored level by level.
///
/// Level 0 is the sequence. A node splits its values by one bit, the most significant first:
/// bit 0 sends a value to the left child, bit 1 to the right, keeping their order. Laid out
/// level by level, every node is a contiguous stretch of its level, with the left child's
/// values first. Row "bits d" holds each value's bit at level d, and "ones d" counts the ones
/// in "bits d" before each position, so that the ones in any stretch take two reads.
struct WaveletTree {
    t: Tracer,
    n: i64,
    levels: i64,
    table: TracedGrid,
    marked: Vec<(i64, i64)>, // cells the last query marked
}

impl WaveletTree {
    fn new(t: &Tracer, sigma: i64, values: &[i64]) -> WaveletTree {
        let n = values.len() as i64;
        let levels = levels_for(sigma);
        let table = t.table("levels", &row_labels(levels), &column_labels(n));
        let mut tree = WaveletTree { t: t.clone(), n, levels, table, marked: Vec::new() };
        tree.build(values);
        tree
    }

    /// The k-th smallest (k from 1) of values[lo..hi]: go left if the range has at least k zeros.
    fn kth_smallest(&mut self, lo: i64, hi: i64, mut k: i64) -> i64 {
        self.clear_marks();
        self.t.note(format!("The {} smallest of positions {lo} to {hi}", ordinal(k)));
        let mut l = lo;
        let mut r = hi + 1; // the range, as positions start <= l <= r <= end in the current node
        let mut start = 0;
        let mut end = self.n;
        let mut value = 0;
        for d in 0..self.levels {
            self.mark_range(d, l, r, "active");
            let ones_start = self.table.get(ones(d), start);
            let ones_l = self.table.get(ones(d), l);
            let ones_r = self.table.get(ones(d), r);
            let ones_end = self.table.get(ones(d), end);
            let zeros_here = (r - l) - (ones_r - ones_l);
            let zeros_node = (end - start) - (ones_end - ones_start);
            let level = format!("Level {d}: {zeros_here} of the range have bit 0, and k = {k}");
            if k <= zeros_here {
                self.t.note(format!("{level} ≤ {zeros_here}: go left"));
                l = start + (l - start) - (ones_l - ones_start); // zeros before l in the node
                r = l + zeros_here;
                end = start + zeros_node;
            } else {
                self.t.note(format!("{level} > {zeros_here}: skip them and go right"));
                k -= zeros_here; // the zeros are all smaller
                l = start + zeros_node + (ones_l - ones_start); // ones before l in the node
                r = l + (ones_r - ones_l);
                start += zeros_node;
                value |= 1 << (self.levels - 1 - d);
            }
            self.t.set("k", k);
        }
        self.mark_range(self.levels, l, r, "path");
        self.t.set("answer", value);
        value
    }

    /// How many times c occurs in values[lo..hi]: follow c's bits down, keeping the part of the range that matches.
    fn rank(&mut self, c: i64, lo: i64, hi: i64) -> i64 {
        self.clear_marks();
        self.t.note(format!("How many {c}s in positions {lo} to {hi}"));
        let mut l = lo;
        let mut r = hi + 1;
        let mut start = 0;
        let mut end = self.n;
        for d in 0..self.levels {
            self.mark_range(d, l, r, "active");
            let bit = (c >> (self.levels - 1 - d)) & 1;
            let ones_start = self.table.get(ones(d), start);
            let ones_l = self.table.get(ones(d), l);
            let ones_r = self.table.get(ones(d), r);
            let ones_end = self.table.get(ones(d), end);
            let zeros_node = (end - start) - (ones_end - ones_start);
            self.t.note(format!(
                "Bit {} of {c} is {bit}: keep the part of the range with bit {bit}",
                self.levels - 1 - d
            ));
            if bit == 0 {
                l = start + (l - start) - (ones_l - ones_start);
                r = start + (r - start) - (ones_r - ones_start);
                end = start + zeros_node;
            } else {
                l = start + zeros_node + (ones_l - ones_start);
                r = start + zeros_node + (ones_r - ones_start);
                start += zeros_node;
            }
            self.t.set("count", r - l);
        }
        self.mark_range(self.levels, l, r, "path");
        self.t.set("answer", r - l);
        r - l
    }

    fn build(&mut self, values: &[i64]) {
        self.t.note("Level 0 is the sequence itself");
        for i in 0..self.n {
            self.table.set(level(0), i, values[i as usize]);
        }
        let mut nodes: Vec<(i64, i64)> = vec![(0, self.n)];
        for d in 0..self.levels {
            let shift = self.levels - 1 - d;
            self.t.note(format!("Level {d}: bit {shift} of each value; 0 goes left, 1 goes right"));
            self.table.set(ones(d), 0, 0);
            let mut count = 0;
            for i in 0..self.n {
                let value = self.table.get(level(d), i);
                let bit = (value >> shift) & 1;
                self.table.set(bits(d), i, bit);
                count += bit;
                self.table.set(ones(d), i + 1, count);
            }
            // Each node passes its 0s, then its 1s, to the next level, each group in its order.
            let mut children = Vec::new();
            for &(start, end) in &nodes {
                let mut at = start;
                for want in 0..=1 {
                    let first = at;
                    for i in start..end {
                        if self.table.value(bits(d), i) == want {
                            let value = self.table.value(level(d), i);
                            self.table.set(level(d + 1), at, value);
                            at += 1;
                        }
                    }
                    children.push((first, at));
                }
            }
            nodes = children;
        }
        self.t.note(format!("Level {} holds the values in sorted order", self.levels));
    }

    /// Mark positions l..r-1 of level d: where the query's values are at this level.
    fn mark_range(&mut self, d: i64, l: i64, r: i64, state: &str) {
        for i in l..r {
            self.table.mark(level(d), i, state);
            self.marked.push((level(d), i));
        }
    }

    fn clear_marks(&mut self) {
        for &(row, col) in &self.marked {
            self.table.mark(row, col, "idle");
        }
        self.marked.clear();
    }
}

fn levels_for(sigma: i64) -> i64 {
    let mut levels = 0;
    while (1 << levels) < sigma {
        levels += 1;
    }
    levels
}

fn apply(tree: &mut WaveletTree, operation: &Json) {
    match operation[0].as_str() {
        "kth_smallest" => {
            tree.kth_smallest(operation[1].as_i64(), operation[2].as_i64(), operation[3].as_i64());
        }
        "rank" => {
            tree.rank(operation[1].as_i64(), operation[2].as_i64(), operation[3].as_i64());
        }
        _ => {}
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut tree = WaveletTree::new(t, input["sigma"].as_i64(), &input["values"].as_i64_vec());
    for operation in input["operations"].as_array() {
        apply(&mut tree, operation);
    }
}
