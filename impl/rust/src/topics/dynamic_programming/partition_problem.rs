//! Partition problem: split the numbers into two groups with equal sums, by subset sum to half the total.

use algoviz::prelude::*;

/// Put every value in `first` or `second` so that both add up to the same. Return false if that cannot be done.
fn partition(values: &TracedArray, first: &mut TracedList<i64>, second: &mut TracedList<i64>, t: &Tracer) -> bool {
    let n = values.size();
    let mut total = 0;
    for i in 0..n {
        total += values.get(i);
    }
    t.set("total", total);
    if total.rem_euclid(2) == 1 {
        t.note(format!(
            "The total {total} is odd: no two groups of whole numbers can have equal sums"
        ));
        return false;
    }
    let half = total.div_euclid(2);
    t.set("half", half);

    // reach[i][s] is 1 if some of the first i values add up to exactly s.
    let mut row_labels = vec!["none".to_string()];
    let mut col_labels = Vec::new();
    for i in 0..n {
        row_labels.push(values.peek(i).to_string());
    }
    for s in 0..=half {
        col_labels.push(s.to_string());
    }
    let mut reach = t.table("reach", &row_labels, &col_labels);
    reach.set(0, 0, 1); // no values add up to 0
    for s in 1..=half {
        reach.set(0, s, 0);
    }
    for i in 1..=n {
        let value = values.peek(i - 1);
        values.pointer("i", i - 1);
        for s in 0..=half {
            let mut reachable = reach.get(i - 1, s); // leave the value out
            if reachable == 0 && value <= s {
                reachable = reach.get(i - 1, s - value); // put the value in
            }
            reach.set(i, s, reachable);
        }
    }
    values.pointer("i", -1);

    if reach.value(n, half) == 0 {
        t.note(format!("No group of the values adds up to {half}"));
        return false;
    }

    // Walk back from the corner. Where the cell above also holds 1, the value was not needed.
    let mut s = half;
    for i in (1..=n).rev() {
        if reach.value(i - 1, s) == 1 {
            reach.mark(i, s, "visited");
            values.mark(i - 1, "visited");
            second.append(values.peek(i - 1));
        } else {
            reach.mark(i, s, "path");
            values.mark(i - 1, "path");
            first.append(values.peek(i - 1));
            s -= values.peek(i - 1);
        }
    }
    true
}

pub fn run(input: &Json, t: &Tracer) {
    let values = t.array("values", input["values"].as_i64_vec());
    let mut first = t.list("first group");
    let mut second = t.list("second group");
    partition(&values, &mut first, &mut second, t);
}
