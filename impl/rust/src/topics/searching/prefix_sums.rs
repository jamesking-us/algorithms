//! Prefix sums answer range-sum queries in O(1); difference arrays apply range updates in O(1).

use algoviz::prelude::*;

/// prefix[i] becomes values[0] + ... + values[i-1]; prefix[0] is 0.
fn build_prefix(values: &TracedArray, prefix: &mut TracedArray) {
    prefix.set(0, 0);
    for i in 0..values.size() {
        let value = values.get(i);
        let before = prefix.get(i);
        prefix.set(i + 1, before + value);
    }
}

/// values[lo] + ... + values[hi], from two entries of the prefix array.
fn range_sum(values: &TracedArray, prefix: &TracedArray, t: &Tracer, lo: i64, hi: i64) -> i64 {
    values.range("query", lo, hi);
    prefix.pointer("hi + 1", hi + 1);
    prefix.pointer("lo", lo);
    let upto_hi = prefix.get(hi + 1);
    let before_lo = prefix.get(lo);
    let total = upto_hi - before_lo;
    t.set("sum", total);
    total
}

struct Update {
    lo: i64,
    hi: i64,
    delta: i64,
}

/// Add delta to values[lo .. hi] for each update, at O(1) per update.
fn apply_updates(values: &mut TracedArray, t: &Tracer, updates: &[Update]) {
    let n = values.size();
    let mut diff = t.array("difference", vec![0; n + 1]);
    // diff[i] = values[i] - values[i-1]: the values are the prefix sums of diff.
    let mut previous = 0;
    for i in 0..n {
        let value = values.get(i);
        diff.set(i, value - previous);
        previous = value;
    }
    for update in updates {
        t.set("delta", update.delta);
        values.range("update", update.lo, update.hi);
        let start = diff.get(update.lo);
        diff.set(update.lo, start + update.delta); // from lo on, everything rises by delta
        let stop = diff.get(update.hi + 1);
        diff.set(update.hi + 1, stop - update.delta); // and from hi + 1 on it falls back
    }
    values.range("update", 1, 0);
    // One pass of prefix sums turns the differences back into values.
    let mut running = 0;
    for i in 0..n {
        let step = diff.get(i);
        running += step;
        values.set(i, running);
    }
}

/// prefix[r][c] becomes the sum of the table's top-left r rows by c columns.
fn build_prefix_2d(table: &TracedGrid, prefix: &mut TracedGrid) {
    for r in 0..=table.rows() {
        prefix.set(r, 0, 0);
    }
    for c in 1..=table.cols() {
        prefix.set(0, c, 0);
    }
    for r in 1..=table.rows() {
        for c in 1..=table.cols() {
            let cell = table.get(r - 1, c - 1);
            let above = prefix.get(r - 1, c);
            let left = prefix.get(r, c - 1);
            let corner = prefix.get(r - 1, c - 1); // counted twice, in above and in left
            prefix.set(r, c, cell + above + left - corner);
        }
    }
}

struct Rectangle {
    r1: i64,
    c1: i64,
    r2: i64,
    c2: i64,
}

/// The sum of table[r1 .. r2][c1 .. c2], from four corners of the prefix table.
fn rectangle_sum(table: &TracedGrid, prefix: &TracedGrid, t: &Tracer, q: &Rectangle) -> i64 {
    for r in q.r1..=q.r2 {
        for c in q.c1..=q.c2 {
            table.mark(r, c, "frontier");
        }
    }
    let whole = prefix.get(q.r2 + 1, q.c2 + 1);
    prefix.mark(q.r2 + 1, q.c2 + 1, "path");
    let above = prefix.get(q.r1, q.c2 + 1);
    prefix.mark(q.r1, q.c2 + 1, "rejected");
    let left = prefix.get(q.r2 + 1, q.c1);
    prefix.mark(q.r2 + 1, q.c1, "rejected");
    let corner = prefix.get(q.r1, q.c1);
    prefix.mark(q.r1, q.c1, "path"); // subtracted twice, so added back once
    let total = whole - above - left + corner;
    t.set("sum", total);
    total
}

fn clear_rectangle(table: &TracedGrid, prefix: &TracedGrid, q: &Rectangle) {
    for r in q.r1..=q.r2 {
        for c in q.c1..=q.c2 {
            table.mark(r, c, "idle");
        }
    }
    prefix.mark(q.r2 + 1, q.c2 + 1, "idle");
    prefix.mark(q.r1, q.c2 + 1, "idle");
    prefix.mark(q.r2 + 1, q.c1, "idle");
    prefix.mark(q.r1, q.c1, "idle");
}

fn numbered(count: usize) -> Vec<String> {
    let mut labels = Vec::new();
    for i in 0..count {
        labels.push(i.to_string());
    }
    labels
}

pub fn run(input: &Json, t: &Tracer) {
    if input.contains("values") {
        let mut values = t.array("values", input["values"].as_i64_vec());
        let queries = input["queries"].as_array();
        if !queries.is_empty() {
            let mut prefix = t.array("prefix", vec![0; values.size() + 1]);
            build_prefix(&values, &mut prefix);
            for query in queries {
                range_sum(&values, &prefix, t, query[0].as_i64(), query[1].as_i64());
            }
            values.range("query", 1, 0);
        }
        let mut updates = Vec::new();
        for update in input["updates"].as_array() {
            updates.push(Update { lo: update[0].as_i64(), hi: update[1].as_i64(), delta: update[2].as_i64() });
        }
        if !updates.is_empty() {
            apply_updates(&mut values, t, &updates);
        }
    }
    if input.contains("table") {
        let table = t.grid("table", &input["table"]);
        let mut prefix_table = t.table("prefix", &numbered(table.rows() + 1), &numbered(table.cols() + 1));
        build_prefix_2d(&table, &mut prefix_table);
        let mut rectangles = Vec::new();
        for q in input["rectangles"].as_array() {
            rectangles.push(Rectangle { r1: q[0].as_i64(), c1: q[1].as_i64(), r2: q[2].as_i64(), c2: q[3].as_i64() });
        }
        for i in 0..rectangles.len() {
            if i > 0 {
                clear_rectangle(&table, &prefix_table, &rectangles[i - 1]);
            }
            rectangle_sum(&table, &prefix_table, t, &rectangles[i]);
        }
    }
}
