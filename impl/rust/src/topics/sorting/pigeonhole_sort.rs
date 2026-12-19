//! Pigeonhole sort: one hole for every value in the range, each value dropped into its own hole, then the holes emptied in order.

use algoviz::prelude::*;

fn pigeonhole_sort(a: &mut TracedArray, t: &Tracer) {
    let n = a.size();
    if n == 0 {
        return;
    }
    t.note("Find the smallest and largest values: the range decides how many holes there are");
    let mut smallest = a.get(0);
    let mut largest = smallest;
    for i in 1..n {
        let v = a.get(i);
        smallest = smallest.min(v);
        largest = largest.max(v);
    }
    t.set("min", smallest);
    t.set("max", largest);
    // Hole h is for the value smallest + h, and is headed by that value.
    let values: Vec<String> = (0..=largest - smallest).map(|h| (smallest + h).to_string()).collect();
    let mut holes = t.labelled_buckets("holes", largest - smallest + 1, &values);

    t.note("Drop each value into its hole");
    for i in 0..n {
        let v = a.get(i);
        let h = v - smallest;
        t.set("hole", h);
        holes.put(h, v);
    }
    t.set("hole", Json::Null);

    t.note("Visit the holes in order and take the values out, first in first out");
    let mut k = 0;
    for h in 0..holes.count() {
        holes.probe(h);
        while holes.size(h) > 0 {
            let v = holes.peek_key(h, 0);
            holes.remove(h, 0);
            a.set(k, v);
            a.mark(k, "done");
            k += 1;
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut a = t.array("a", input["values"].as_i64_vec());
    pigeonhole_sort(&mut a, t);
}
