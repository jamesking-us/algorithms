//! Linear search: look at every element in turn until the target turns up.

use algoviz::prelude::*;

/// Return the index of the first element equal to target, or None if there is none.
fn linear_search(a: &TracedArray, t: &Tracer, target: i64) -> Option<usize> {
    t.set("target", target);
    for i in 0..a.size() {
        a.pointer("i", i);
        if a.get(i) == target {
            a.mark(i, "path");
            return Some(i);
        }
        a.mark(i, "rejected");
    }
    a.pointer("i", -1);
    t.note("Every element was checked: the target is not in the array");
    None
}

pub fn run(input: &Json, t: &Tracer) {
    let a = t.array("a", input["values"].as_i64_vec());
    linear_search(&a, t, input["target"].as_i64());
}
