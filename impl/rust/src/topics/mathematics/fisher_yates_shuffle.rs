//! Fisher-Yates shuffle: put the values in a uniformly random order with one pass of swaps.

use algoviz::prelude::*;

/// Shuffle the array in place so that every ordering is equally likely.
fn fisher_yates_shuffle(a: &mut TracedArray, prng: &mut Prng) {
    for i in (1..a.size()).rev() {
        a.range("unshuffled part", 0, i);
        let j = prng.next_int(i + 1); // any position of the unshuffled part, i itself included
        a.pointer("j", j);
        a.swap(i, j);
        a.mark(i, "done");
    }
    a.range("unshuffled part", 0, -1);
    a.pointer("j", -1);
    if a.size() > 0 {
        a.mark(0, "done"); // the one value left has nowhere else to go
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    let mut prng = Prng::new(input["seed"].as_u64());
    fisher_yates_shuffle(&mut a, &mut prng);
}
