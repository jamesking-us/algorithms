//! Bead sort (gravity sort): each value is a row of beads on vertical rods; let the beads fall and read the rows.

use algoviz::prelude::*;

const BEAD: &str = "●";

/// Sort a, whose values are non-negative and at most the number of rods (beads.cols()).
fn bead_sort(a: &mut TracedArray, beads: &mut TracedGrid, t: &Tracer) {
    let n = a.size();
    let rods = beads.cols();
    // Thread the beads: row i holds a[i] beads, pushed against the left.
    t.note("Thread a[i] beads onto row i, one on each of the first a[i] rods");
    let mut held = vec![vec![false; rods]; n]; // held[r][c]: a bead at row r on rod c?
    for i in 0..n {
        let value = a.get(i) as usize;
        for c in 0..value {
            beads.set_text(i, c, BEAD);
            held[i][c] = true;
        }
    }
    // Let the beads fall: on every rod they slide down and pile up at the bottom.
    t.note("Let the beads fall: on each rod they slide down and pile up from the bottom row");
    for c in 0..rods {
        t.set("rod", c + 1);
        let mut count = 0;
        for row in &held {
            if row[c] {
                count += 1;
            }
        }
        t.set("beads on the rod", count);
        for r in 0..n {
            let below = r >= n - count; // after the fall the bottom `count` rows of the rod hold a bead
            if held[r][c] && !below {
                beads.clear(r, c);
            } else if below && !held[r][c] {
                beads.set_text(r, c, BEAD);
            }
            held[r][c] = below;
        }
    }
    t.set("rod", Json::Null);
    t.set("beads on the rod", Json::Null);
    // Read the rows from the top: each row now holds the next smallest value.
    t.note("Read the rows from the top: count the beads in each");
    for r in 0..n {
        let mut count = 0;
        while count < rods && held[r][count] {
            count += 1;
        }
        a.set(r, count);
        a.mark(r, "done");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let values = input["values"].as_i64_vec();
    let rods = values.iter().copied().max().unwrap_or(0);
    let rows: Vec<String> = (0..values.len()).map(|i| i.to_string()).collect();
    let mut a = t.array("a", values);
    let cols: Vec<String> = (0..rods).map(|c| (c + 1).to_string()).collect();
    let mut beads = t.table("beads", &rows, &cols);
    bead_sort(&mut a, &mut beads, t);
}
