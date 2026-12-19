//! Mixture-of-experts routing: a layer holds several expert networks, and a small gate scores every
//! expert for every token. Each token is sent only to its two best experts, whose gate weights are
//! renormalised to add up to 1. If the gate favours one expert that expert does almost all the work;
//! a capacity limit sends the overflow to each token's next choice and evens the load.
//!
//! The gate scores are given in the input and the experts themselves are not run: the routing is the
//! real mechanism, the numbers are made up.

use algoviz::prelude::*;

const TOP: usize = 2; // experts per token

/// The experts from highest gate score to lowest; equal scores keep their order.
fn ranking(scores: &[f64]) -> Vec<usize> {
    let mut order: Vec<usize> = Vec::new();
    for e in 0..scores.len() {
        let mut at = order.len();
        while at > 0 && scores[order[at - 1]] < scores[e] {
            at -= 1;
        }
        order.insert(at, e);
    }
    order
}

/// A softmax over the chosen experts only, in whole percent that add up to 100.
fn weights_of(scores: &[f64], chosen: &[usize]) -> Vec<i64> {
    let mut percent = Vec::new();
    if chosen.is_empty() {
        return percent;
    }
    let mut raised = Vec::new();
    let mut total = 0.0;
    for &e in chosen {
        raised.push(fmath::exp(scores[e] - scores[chosen[0]]));
        total += raised[raised.len() - 1];
    }
    let mut sum = 0;
    for &value in &raised {
        percent.push((value / total * 100.0 + 0.5).floor() as i64);
        sum += percent[percent.len() - 1];
    }
    percent[0] += 100 - sum; // rounding may leave the sum one off: the best expert absorbs it
    percent
}

/// Send each token, in order, to its best experts that still have room. Returns each token's experts.
fn route(
    gate: &TracedGrid,
    names: &[String],
    capacity: i64,
    weights: &mut TracedGrid,
    load: &mut TracedArray,
    t: &Tracer,
) -> Vec<Vec<usize>> {
    let tokens = gate.rows();
    let experts = gate.cols();
    let mut counts = vec![0i64; experts];
    let mut routes = Vec::new();
    let mut moved = 0;
    let mut dropped = 0;
    for i in 0..tokens {
        t.set("token", names[i].as_str());
        let mut scores = Vec::new();
        for e in 0..experts {
            scores.push(gate.real_value(i, e));
        }
        let mut chosen = Vec::new();
        let mut overflowed = false;
        for e in ranking(&scores) {
            if chosen.len() == TOP {
                break;
            }
            if capacity > 0 && counts[e] == capacity {
                gate.mark(i, e, "rejected"); // this expert is full: fall through to the next choice
                overflowed = true;
                continue;
            }
            chosen.push(e);
            gate.mark(i, e, if overflowed { "frontier" } else { "done" });
            counts[e] += 1;
            load.set(e, counts[e]);
        }
        if overflowed {
            moved += 1;
            t.set("tokens moved to a later choice", moved);
        }
        if chosen.len() < TOP {
            dropped += TOP - chosen.len();
            t.set("places left unfilled", dropped);
        }
        let percent = weights_of(&scores, &chosen);
        for (k, &e) in chosen.iter().enumerate() {
            weights.set(i, e, percent[k]);
        }
        routes.push(chosen);
    }
    routes
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "One of the token's two best experts");
    t.legend("rejected", "Expert full");
    t.legend("frontier", "A later choice, taken after an overflow");
    t.legend("pivot", "Busiest expert");
    let gate = t.grid("gate scores", &input["gate"]);
    let tokens = input["gate"]["row_labels"].as_string_vec();
    let experts = input["gate"]["col_labels"].as_string_vec();
    let count = experts.len();
    let mut weights = t.table("weights in percent", &tokens, &experts);
    let mut load = t.array("tokens per expert", vec![0; experts.len()]);
    let capacity = input["capacity"].as_i64();
    if capacity > 0 {
        t.set("capacity per expert", capacity);
    }
    let routes = route(&gate, &tokens, capacity, &mut weights, &mut load, t);
    let mut busiest = 0;
    for e in 0..count {
        if load.peek(e) > load.peek(busiest) {
            busiest = e;
        }
    }
    let mut slots = 0;
    for chosen in &routes {
        slots += chosen.len();
    }
    if load.peek(busiest) * count as i64 > slots as i64 {
        load.mark(busiest, "pivot");
    }
    let mut even = (slots / count).to_string();
    if slots % count != 0 {
        even += &format!(" or {}", slots / count + 1);
    }
    t.note(format!(
        "{} handles {} of the {} token-expert pairs; an even split would give each expert {}",
        experts[busiest],
        load.peek(busiest),
        slots,
        even
    ));
}
