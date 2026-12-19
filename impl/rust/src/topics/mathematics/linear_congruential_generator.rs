//! Linear congruential generator: pseudo-random numbers from one multiplication, one addition and one remainder.

use algoviz::prelude::*;

/// Where the sequence starts to repeat: how many numbers come before the cycle, and how long the cycle is.
#[allow(dead_code)]
struct Cycle {
    lead: usize,
    period: usize,
}

/// The whole generator: each number is computed from the one before it and from nothing else.
/// The product is taken in 128 bits, where it cannot overflow.
fn next_state(state: i64, multiplier: i64, increment: i64, modulus: i64) -> i64 {
    ((multiplier as i128 * state as i128 + increment as i128) % modulus as i128) as i64
}

/// Generate `count` numbers after the seed, watching for the first one that comes back.
/// Return the cycle, or nothing if no number came back.
/// The seed must be below the modulus, and the modulus, multiplier and increment below 2^31.
fn generate(multiplier: i64, increment: i64, modulus: i64, seed: i64, count: usize, t: &Tracer) -> Option<Cycle> {
    let mut numbers = vec![0; count + 1];
    numbers[0] = seed;
    let mut sequence = t.array("sequence", numbers);
    let mut first_seen: Vec<Option<usize>> = vec![None; modulus as usize]; // first_seen[x]: the position where x first appeared
    first_seen[seed as usize] = Some(0);
    let mut lead = 0;
    let mut period = 0; // the period stays 0 until a number comes back
    let mut state = seed;
    for i in 1..=count {
        state = next_state(state, multiplier, increment, modulus);
        sequence.set(i, state);
        if period > 0 {
            sequence.range("repeat", lead + period, i);
        } else if let Some(seen) = first_seen[state as usize] {
            // The same number again. The next one depends only on this one, so everything repeats.
            lead = seen;
            period = i - lead;
            sequence.mark(lead, "active");
            sequence.mark(i, "active");
            sequence.range("generated", 0, -1);
            if lead > 0 {
                sequence.range("lead-in", 0, lead - 1);
            }
            sequence.range("cycle", lead, i - 1);
            sequence.range("repeat", i, i);
            t.set("period", period);
        } else {
            first_seen[state as usize] = Some(i);
            sequence.range("generated", 0, i);
        }
    }
    if period == 0 {
        return None;
    }
    Some(Cycle { lead, period })
}

pub fn run(input: &Json, t: &Tracer) {
    generate(
        input["multiplier"].as_i64(),
        input["increment"].as_i64(),
        input["modulus"].as_i64(),
        input["seed"].as_i64(),
        input["count"].as_usize(),
        t,
    );
}
