//! Fractional knapsack: fill a knapsack with the most value when items can be cut, by taking the best value per weight first.

use algoviz::prelude::*;

const WEIGHT: usize = 0; // the columns of the table
const VALUE: usize = 1;
const TAKEN: usize = 2;

/// What was packed: the weight taken of each item, and the value of it all.
type Packed = (Vec<i64>, f64);

/// Items are named A, B, C, ... in input order.
fn name(k: usize) -> String {
    ((b'A' + k as u8) as char).to_string()
}

/// Return the weight taken of each item, and the value of what was taken. Weights are positive.
fn fractional_knapsack(weights: &[i64], values: &[i64], capacity: i64, t: &Tracer) -> Packed {
    let n = weights.len();
    let mut order: Vec<usize> = (0..n).collect();
    // Best value per unit of weight first; equal ratios stay in input order.
    // values[i] / weights[i] > values[j] / weights[j]. Multiplying both sides by the two weights
    // compares the same thing with nothing rounded.
    order.sort_by(|&i, &j| (values[j] * weights[i]).cmp(&(values[i] * weights[j])));
    let mut names = Vec::new();
    for &k in &order {
        names.push(name(k));
    }
    let mut table = t.table("items", &names, &["w", "v", "take"]);
    for row in 0..n {
        table.set(row, WEIGHT, weights[order[row]]);
        table.set(row, VALUE, values[order[row]]);
    }

    let mut taken = vec![0; n];
    let mut total = 0.0;
    let mut room = capacity;
    t.set("room", room);
    for row in 0..n {
        let k = order[row];
        let weight = table.get(row, WEIGHT);
        let take = weight.min(room);
        taken[k] = take;
        table.set(row, TAKEN, take);
        if take == 0 {
            table.mark(row, TAKEN, "rejected"); // the knapsack is already full
            continue;
        }
        table.mark(row, TAKEN, "path");
        if take < weight {
            t.note(format!(
                "Item {} does not fit whole: take {take} of its {weight}, and the same share of its value",
                name(k)
            ));
        }
        total += values[k] as f64 * take as f64 / weight as f64;
        room -= take;
        t.set("room", room);
        t.set("total value", total);
    }
    (taken, total)
}

pub fn run(input: &Json, t: &Tracer) {
    fractional_knapsack(
        &input["weights"].as_i64_vec(),
        &input["values"].as_i64_vec(),
        input["capacity"].as_i64(),
        t,
    );
}
