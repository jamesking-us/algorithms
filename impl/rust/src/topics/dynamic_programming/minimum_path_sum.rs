//! Minimum path sum: the cheapest way across a grid of costs, moving only right or down.

use algoviz::prelude::*;

/// The labels 0, 1, ..., count - 1.
fn numbers(count: usize) -> Vec<String> {
    (0..count).map(|k| k.to_string()).collect()
}

/// Return the cells, as numbers, of a cheapest path from the top left corner to the bottom right one.
fn minimum_path_sum(cost: &TracedGrid, t: &Tracer) -> Vec<usize> {
    let rows = cost.rows();
    let cols = cost.cols();
    let mut total = t.table("total", &numbers(rows), &numbers(cols));
    // total[r][c]: the cost of the cheapest path from the top left corner to (r, c), both ends included

    for r in 0..rows {
        for c in 0..cols {
            let here = cost.get(r, c);
            if r == 0 && c == 0 {
                total.set(r, c, here);
            } else if r == 0 {
                let left = total.get(r, c - 1);
                total.set(r, c, left + here); // the top row is reached only from the left
            } else if c == 0 {
                let above = total.get(r - 1, c);
                total.set(r, c, above + here); // the left column is reached only from above
            } else {
                let above = total.get(r - 1, c);
                let left = total.get(r, c - 1);
                total.set(r, c, above.min(left) + here);
            }
        }
    }
    t.set("cheapest", total.value(rows - 1, cols - 1));

    // Walk back from the bottom right corner, each time to the cheaper of the cells above and to the left.
    let mut path = Vec::new();
    let mut r = rows - 1;
    let mut c = cols - 1;
    loop {
        total.mark(r, c, "path");
        cost.mark(r, c, "path");
        path.push(cost.cell(r, c));
        if r == 0 && c == 0 {
            break;
        }
        if r == 0 {
            c -= 1;
        } else if c == 0 || total.value(r - 1, c) <= total.value(r, c - 1) {
            r -= 1;
        } else {
            c -= 1;
        }
    }
    path.reverse();
    path
}

pub fn run(input: &Json, t: &Tracer) {
    let cost = t.grid("cost", &input["cost"]);
    minimum_path_sum(&cost, t);
}
