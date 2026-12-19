//! Unbounded knapsack: the most valuable load that fits, when every item can be taken as often as you like.

use algoviz::prelude::*;

/// Return the items, by index and with repeats, of a most valuable load whose total weight fits in capacity.
fn unbounded_knapsack(weights: &TracedArray, values: &TracedArray, capacity: i64, t: &Tracer) -> Vec<usize> {
    let n = weights.size();
    let mut best = t.array("best", vec![0; capacity as usize + 1]);
    // best[c]: the most value that fits in capacity c

    for c in 1..=capacity {
        best.pointer("capacity", c);
        let mut top = 0; // leave the knapsack empty
        for k in 0..n {
            let weight = weights.get(k);
            if weight <= c {
                let rest = best.get(c - weight); // fill what is left after one copy of item k
                let value = values.get(k);
                if rest + value > top {
                    top = rest + value;
                }
            }
        }
        best.set(c, top);
    }
    best.pointer("capacity", -1);
    t.set("best value", best.peek(capacity));

    // Walk back: at each capacity find an item whose copy, added to the best for what remains, gives the best.
    let mut taken = Vec::new();
    let mut c = capacity;
    while c > 0 {
        let mut found = None;
        for k in 0..n {
            let weight = weights.peek(k);
            if weight <= c && best.peek(c - weight) + values.peek(k) == best.peek(c) {
                found = Some(k);
                break;
            }
        }
        let Some(found) = found else {
            break; // nothing fits in what is left
        };
        best.mark(c, "path");
        weights.mark(found, "path");
        values.mark(found, "path");
        taken.push(found);
        c -= weights.peek(found);
    }
    if c > 0 {
        t.set("left empty", c);
    }
    let items = taken.iter().map(|k| k.to_string()).collect::<Vec<_>>().join(", ");
    t.set("items", items.as_str());
    taken
}

pub fn run(input: &Json, t: &Tracer) {
    let weights = t.array("weights", input["weights"].as_i64_vec());
    let values = t.array("values", input["values"].as_i64_vec());
    unbounded_knapsack(&weights, &values, input["capacity"].as_i64(), t);
}
