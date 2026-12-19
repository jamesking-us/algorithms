//! Binary search on the answer: the smallest ship capacity that delivers every package in time.

use algoviz::prelude::*;

/// Load packages in order, starting a new day whenever the next one would not fit.
/// Return whether that takes at most `days` days. Every package must weigh at most `capacity`.
fn ships_in_time(weights: &TracedArray, t: &Tracer, capacity: i64, days: i64) -> bool {
    t.enter("ships_in_time", &[("capacity", capacity.into())]);
    let mut day = 1;
    let mut load = 0;
    let mut first = 0;
    t.set("day", day);
    for i in 0..weights.size() {
        let weight = weights.get(i);
        if load + weight > capacity {
            // does not fit: it goes on the next day
            day += 1;
            load = 0;
            first = i;
            t.set("day", day);
            if day > days {
                weights.range("day", 1, 0);
                t.exit();
                return false;
            }
        }
        load += weight;
        weights.range("day", first, i);
    }
    weights.range("day", 1, 0);
    t.exit();
    true
}

/// Return the smallest capacity that ships every package, in order, within `days` days.
fn least_capacity(weights: &TracedArray, t: &Tracer, days: i64) -> i64 {
    t.set("days", days);
    let mut lo = 0;
    let mut hi = 0;
    for i in 0..weights.size() {
        let weight = weights.peek(i);
        lo = lo.max(weight); // a ship must carry the heaviest package
        hi += weight; // carrying everything at once always works
    }
    t.set("lo", lo);
    t.set("hi", hi);
    while lo < hi {
        let capacity = lo + (hi - lo) / 2;
        if ships_in_time(weights, t, capacity, days) {
            hi = capacity; // works: the answer is this or smaller
            t.set("hi", hi);
        } else {
            lo = capacity + 1; // too small: so is everything below it
            t.set("lo", lo);
        }
    }
    t.set("day", Json::Null);
    t.set("answer", lo);
    lo
}

pub fn run(input: &Json, t: &Tracer) {
    let weights = t.array("weights", input["weights"].as_i64_vec());
    least_capacity(&weights, t, input["days"].as_i64());
}
