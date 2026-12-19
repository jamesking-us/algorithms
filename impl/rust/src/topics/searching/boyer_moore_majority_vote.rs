//! Boyer-Moore majority vote: one candidate and one counter find the value held by more than half.

use algoviz::prelude::*;

/// Return the value that fills more than half of a, or -1 if there is none. Values are >= 0.
fn majority(a: &TracedArray, t: &Tracer) -> i64 {
    // Pass 1: each value votes for the candidate or against it; a new candidate starts at zero votes.
    let mut candidate = -1;
    let mut count = 0;
    let mut held: i64 = -1;
    for i in 0..a.size() {
        a.pointer("i", i);
        let value = a.get(i);
        if count == 0 {
            if held >= 0 {
                a.mark(held, "idle");
            }
            candidate = value;
            held = i as i64;
            a.mark(held, "pivot");
            t.set("candidate", candidate);
        }
        if value == candidate {
            count += 1;
        } else {
            count -= 1;
        }
        t.set("count", count);
    }
    a.pointer("i", -1);

    // Pass 2: the survivor is the only possible majority. Count it to be sure.
    let mut occurrences = 0;
    for i in 0..a.size() {
        a.pointer("i", i);
        if a.get(i) == candidate {
            occurrences += 1;
            a.mark(i, "target");
            t.set("occurrences", occurrences);
        } else {
            a.mark(i, "rejected");
        }
    }
    a.pointer("i", -1);
    if 2 * occurrences > a.size() {
        t.set("majority", candidate);
        return candidate;
    }
    t.note("The candidate fills only half or less: there is no majority");
    -1
}

pub fn run(input: &Json, t: &Tracer) {
    let a = t.array("a", input["values"].as_i64_vec());
    majority(&a, t);
}
