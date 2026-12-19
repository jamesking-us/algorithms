//! Activity selection: fit the most activities into one room by always taking the one that finishes first.

use algoviz::prelude::*;

const START: usize = 0; // the columns of the table
const FINISH: usize = 1;

/// Activities are named A, B, C, ... in input order.
fn name(k: usize) -> String {
    ((b'A' + k as u8) as char).to_string()
}

/// Return the indices of a largest set of activities of which no two overlap.
/// Every activity finishes after it starts. One may start at the moment another finishes.
fn select_activities(starts: &[i64], finishes: &[i64], t: &Tracer) -> Vec<usize> {
    let n = starts.len();
    let mut order: Vec<usize> = (0..n).collect();
    // Earliest finish first; ties stay in input order.
    order.sort_by_key(|&i| finishes[i]);
    let mut names = Vec::new();
    for &k in &order {
        names.push(name(k));
    }
    let mut table = t.table("activities", &names, &["from", "to"]);
    for row in 0..n {
        table.set(row, START, starts[order[row]]);
        table.set(row, FINISH, finishes[order[row]]);
    }

    let mut chosen = Vec::new();
    let mut free_from = 0; // when the last chosen activity finishes
    for row in 0..n {
        let start = table.get(row, START);
        if chosen.is_empty() || start >= free_from {
            chosen.push(order[row]);
            free_from = table.get(row, FINISH);
            t.set("free from", free_from);
            table.mark(row, START, "path");
            table.mark(row, FINISH, "path");
        } else {
            table.mark(row, START, "rejected"); // it starts before the room is free
            table.mark(row, FINISH, "rejected");
        }
    }
    t.set("chosen", chosen.len());
    chosen
}

pub fn run(input: &Json, t: &Tracer) {
    select_activities(&input["starts"].as_i64_vec(), &input["finishes"].as_i64_vec(), t);
}
