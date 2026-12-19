//! Catalan numbers: count the ways to write n matching pairs of brackets, from the counts for fewer pairs.

use algoviz::prelude::*;

/// Every sequence of matching brackets with this many pairs, written as "(" inside ")" after.
/// They come grouped by how many pairs the first bracket encloses, as in the recurrence.
fn bracket_sequences(pairs: i64) -> Vec<String> {
    if pairs == 0 {
        return vec![String::new()];
    }
    let mut found = Vec::new();
    for inside in 0..pairs {
        for a in bracket_sequences(inside) {
            for b in bracket_sequences(pairs - 1 - inside) {
                found.push(format!("({a}){b}"));
            }
        }
    }
    found
}

/// Return C(n), the number of sequences of n matching bracket pairs, and list the sequences of `listed` pairs.
fn catalan(n: i64, listed: i64, t: &Tracer) -> i64 {
    let mut sizes = Vec::new();
    for m in 0..=n {
        sizes.push(m.to_string());
    }
    let mut numbers = t.table("catalan", &["C"], &sizes); // catalan[m]: C(m)
    let mut pair_labels = Vec::new();
    for m in 1..=n {
        pair_labels.push(if m == 1 {
            "1 pair".to_string()
        } else {
            format!("{m} pairs")
        });
    }
    let inside_labels = &sizes[..sizes.len() - 1];
    let mut terms = t.table("terms", &pair_labels, inside_labels);
    // terms[m - 1][i]: the sequences of m pairs whose first bracket encloses i pairs, C(i) * C(m - 1 - i)
    numbers.set(0, 0, 1); // one sequence with no brackets: the empty one

    for m in 1..=n {
        let mut total = 0;
        for i in 0..m {
            let inside = numbers.get(0, i); // what the first bracket encloses
            let after = numbers.get(0, m - 1 - i); // what follows it
            terms.set(m - 1, i, inside * after);
            total += inside * after;
        }
        numbers.set(0, m, total);
    }
    t.set(format!("C({n})"), numbers.value(0, n));

    // Write out the sequences of `listed` pairs, one group of the recurrence at a time.
    for pairs_inside in 0..listed {
        let pairs_after = listed - 1 - pairs_inside;
        let shape = format!("({pairs_inside}){pairs_after}");
        let mut group = t.text(&shape, ""); // named after its shape: ( inside ) after
        terms.mark(listed - 1, pairs_inside, "active");
        for a in bracket_sequences(pairs_inside) {
            for b in bracket_sequences(pairs_after) {
                let separator = if group.size() == 0 { "" } else { " " };
                group.append(&format!("{separator}({a}){b}"));
            }
        }
        terms.mark(listed - 1, pairs_inside, "done");
    }
    numbers.value(0, n)
}

pub fn run(input: &Json, t: &Tracer) {
    catalan(input["n"].as_i64(), input["list"].as_i64(), t);
}
