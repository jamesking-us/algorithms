//! Combinations: every way to choose k of n values, by backtracking, skipping branches that cannot reach k.

use algoviz::prelude::*;

type Results = Vec<Vec<i64>>;

/// The values in `picked` are chosen. Choose the rest from positions start and later.
fn choose(
    a: &TracedArray,
    t: &Tracer,
    chosen: &mut TracedStack<i64>,
    k: i64,
    start: i64,
    picked: &mut Vec<i64>,
    found: &mut Results,
) {
    let need = k - picked.len() as i64;
    t.enter("choose", &[("start", start.into()), ("need", need.into())]);
    if need == 0 {
        found.push(picked.clone()); // k values chosen: one combination
        t.set("combinations", found.len());
        let mut latest = String::new();
        for (p, value) in picked.iter().enumerate() {
            latest += &format!("{}{}", if p > 0 { ", " } else { "" }, value);
        }
        t.set("latest", latest);
        t.exit();
        return;
    }
    let n = a.size() as i64;
    a.range("candidates", start, n - 1);
    for i in start..n {
        if n - i < need {
            // Prune: fewer values are left than are still needed, so no choice from here can succeed.
            a.range("too few left", i, n - 1);
            a.range("too few left", 0, -1);
            break;
        }
        let value = a.get(i);
        picked.push(value);
        chosen.push(value);
        a.mark(i, "path");
        choose(a, t, chosen, k, i + 1, picked, found);
        a.range("candidates", start, n - 1);
        picked.pop(); // undo the choice, so the next value takes its place
        chosen.pop();
        a.mark(i, "idle");
    }
    t.exit();
}

/// Return every k-element subset of the values, each in the order the values appear.
fn combinations(a: &TracedArray, t: &Tracer, k: i64) -> Results {
    let mut chosen = t.stack("chosen");
    let mut found = Results::new();
    let mut picked = Vec::new();
    choose(a, t, &mut chosen, k, 0, &mut picked, &mut found);
    a.range("candidates", 0, -1);
    found
}

pub fn run(input: &Json, t: &Tracer) {
    let a = t.array("values", input["values"].as_i64_vec());
    t.legend("path", "Chosen");
    combinations(&a, t, input["k"].as_i64());
}
