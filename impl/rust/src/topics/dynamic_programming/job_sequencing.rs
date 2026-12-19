//! Job sequencing with deadlines: earn the most by doing the best jobs, each in the latest free slot it allows.

use algoviz::prelude::*;

const DEADLINE: usize = 0; // the columns of the jobs table
const PROFIT: usize = 1;
const SLOT: usize = 2;

/// Jobs are named A, B, C, ... in input order.
fn name(k: usize) -> String {
    ((b'A' + k as u8) as char).to_string()
}

/// Each job takes one unit of time and earns its profit if it is done by its deadline.
/// Return the job done in each time slot 1, 2, ... (by input index), or none for an idle slot.
///
/// There is at least one job, every deadline is at least 1, and every profit is positive.
fn sequence(deadlines: &[i64], profits: &[i64], t: &Tracer) -> Vec<Option<usize>> {
    let n = deadlines.len();
    let mut order: Vec<usize> = (0..n).collect();
    // Most profitable first; ties stay in input order.
    order.sort_by(|&i, &j| profits[j].cmp(&profits[i]));
    let mut names = Vec::new();
    for &k in &order {
        names.push(name(k));
    }
    let mut jobs = t.table("jobs", &names, &["deadline", "profit", "slot"]);
    for row in 0..n {
        jobs.set(row, DEADLINE, deadlines[order[row]]);
        jobs.set(row, PROFIT, profits[order[row]]);
    }
    let last = *deadlines.iter().max().unwrap();
    let mut slot_names = Vec::new();
    for s in 1..=last {
        slot_names.push(s.to_string());
    }
    let mut slots = t.table("slots", &["profit"], &slot_names); // an empty slot reads 0

    let mut done_in = vec![None; last as usize];
    let mut total = 0;
    for row in 0..n {
        let deadline = jobs.get(row, DEADLINE);
        let profit = jobs.get(row, PROFIT);
        // The latest free slot by the deadline, which leaves the earlier slots for jobs due sooner.
        let mut slot = deadline;
        while slot >= 1 && slots.get(0, slot - 1) != 0 {
            slot -= 1;
        }
        if slot >= 1 {
            slots.set(0, slot - 1, profit);
            jobs.set(row, SLOT, slot);
            jobs.mark(row, PROFIT, "path");
            done_in[(slot - 1) as usize] = Some(order[row]);
            total += profit;
            t.set("profit", total);
        } else {
            jobs.mark(row, PROFIT, "rejected"); // every slot up to its deadline is taken
        }
    }
    done_in
}

pub fn run(input: &Json, t: &Tracer) {
    sequence(&input["deadlines"].as_i64_vec(), &input["profits"].as_i64_vec(), t);
}
