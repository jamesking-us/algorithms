//! Bogosort: shuffle the values at random until they happen to come out in order.

use algoviz::prelude::*;

/// Is every value at most the one after it? Stops at the first pair out of order.
fn is_sorted(a: &TracedArray) -> bool {
    for i in 0..a.size() as i64 - 1 {
        if a.less(i + 1, i) {
            return false;
        }
    }
    true
}

/// Fisher-Yates, so every order is equally likely: position i swaps with a random position up to i.
fn shuffle(a: &mut TracedArray, prng: &mut Prng) {
    for i in (1..a.size() as i64).rev() {
        let j = prng.next_int(i + 1);
        if j != i {
            a.swap(i, j);
        }
    }
}

/// Shuffle a until it is sorted, giving up after max_shuffles shuffles. Returns whether it is sorted.
fn bogosort(a: &mut TracedArray, prng: &mut Prng, t: &Tracer, max_shuffles: i64) -> bool {
    let mut shuffles = 0;
    while !is_sorted(a) {
        if shuffles == max_shuffles {
            t.note(format!("Still not sorted after {max_shuffles} shuffles: giving up"));
            return false;
        }
        shuffle(a, prng);
        shuffles += 1;
        t.set("shuffles", shuffles);
    }
    for i in 0..a.size() {
        a.mark(i, "done");
    }
    true
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    let mut prng = Prng::new(input["seed"].as_u64());
    bogosort(&mut a, &mut prng, t, input["max_shuffles"].as_i64());
}
