//! Typosquat check: before installing a package, compare its name with the names in a registry of known
//! packages. A name that is in the registry passes. A name that is not, but is only an edit or two away from
//! one that is, is probably a typo, or a trap registered by someone who counts on that typo. A name that is
//! near nothing may have been made up. The edit distance is the classic dynamic programme; two cheap lower
//! bounds on it, from the lengths and from the letter counts, skip most of the registry without it.

use algoviz::prelude::*;

const LENGTH_GAP: usize = 0; // the columns of the registry table
const LETTER_GAP: usize = 1;
const DISTANCE: usize = 2;

/// The difference in length. Every insertion or deletion changes the length by one, so the edit
/// distance is at least this.
fn length_gap(a: &str, b: &str) -> i64 {
    (a.len() as i64 - b.len() as i64).abs()
}

/// Count the letters that `a` has too many of and the letters it has too few of, compared with `b`. One
/// edit can fix at most one of each, so the edit distance is at least the larger count.
fn letter_gap(a: &str, b: &str) -> i64 {
    let mut counts = vec![0i64; 128]; // one counter per ASCII character
    for &ch in a.as_bytes() {
        counts[ch as usize] += 1;
    }
    for &ch in b.as_bytes() {
        counts[ch as usize] -= 1;
    }
    let mut too_many = 0;
    let mut too_few = 0;
    for &count in &counts {
        if count > 0 {
            too_many += count;
        } else {
            too_few -= count;
        }
    }
    too_many.max(too_few)
}

/// The fewest single-letter insertions, deletions and substitutions that turn `a` into `b`. Cell (i, j)
/// holds the distance between the first i letters of `a` and the first j of `b`.
fn edit_distance(a: &str, b: &str, table: &mut TracedGrid) -> i64 {
    let a = a.as_bytes();
    let b = b.as_bytes();
    let n = a.len();
    let m = b.len();
    for i in 0..=n {
        table.set(i, 0, i);
    }
    for j in 1..=m {
        table.set(0, j, j);
    }
    for i in 1..=n {
        for j in 1..=m {
            let change = if a[i - 1] == b[j - 1] { 0 } else { 1 };
            let mut best = table.value(i - 1, j - 1) + change; // keep or substitute a letter
            best = best.min(table.value(i - 1, j) + 1); // delete a letter of a
            best = best.min(table.value(i, j - 1) + 1); // insert a letter of b
            table.set(i, j, best);
        }
    }
    table.value(n, m)
}

/// The row and column headings of a distance table: an empty one, then each letter.
fn letters(name: &str) -> Vec<String> {
    let mut labels = vec![String::new()];
    for ch in name.chars() {
        labels.push(ch.to_string());
    }
    labels
}

struct Verdict {
    kind: &'static str,     // "known", "near" or "unknown"
    nearest: Option<usize>, // the registry entry the name is or is nearest to, None if none is within the limit
    distance: i64,
}

/// Decide whether to trust a package name.
fn check(proposed: &str, registry: &[String], limit: i64, board: &mut TracedGrid, t: &Tracer) -> Verdict {
    let mut nearest = None;
    let mut best = limit + 1;
    let mut computed = 0; // how many edit distances had to be worked out in full
    for k in 0..registry.len() {
        let name = &registry[k];
        if name == proposed {
            board.set(k, DISTANCE, 0);
            board.mark(k, DISTANCE, "done");
            return Verdict { kind: "known", nearest: Some(k), distance: 0 };
        }
        let mut gap = length_gap(proposed, name);
        board.set(k, LENGTH_GAP, gap);
        if gap > limit {
            board.mark(k, LENGTH_GAP, "rejected");
            continue;
        }
        gap = letter_gap(proposed, name);
        board.set(k, LETTER_GAP, gap);
        if gap > limit {
            board.mark(k, LETTER_GAP, "rejected");
            continue;
        }
        let mut table = t.table(&format!("distance to {name}"), &letters(proposed), &letters(name));
        let distance = edit_distance(proposed, name, &mut table);
        computed += 1;
        t.set("edit distances computed", computed);
        board.set(k, DISTANCE, distance);
        if distance <= limit {
            table.mark(proposed.len(), name.len(), "target");
            board.mark(k, DISTANCE, "target");
        } else {
            table.mark(proposed.len(), name.len(), "visited");
            board.mark(k, DISTANCE, "visited");
        }
        if distance < best {
            best = distance;
            nearest = Some(k);
        }
    }
    if nearest.is_some() {
        return Verdict { kind: "near", nearest, distance: best };
    }
    Verdict { kind: "unknown", nearest: None, distance: best }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "The same name");
    t.legend("rejected", "Too far already: skipped");
    t.legend("target", "Near: probably the name that was meant");
    t.legend("visited", "Not near");
    let proposed = input["proposed"].as_str();
    let registry = input["registry"].as_string_vec();
    let limit = input["max_distance"].as_i64();
    t.set("proposed name", proposed);
    t.set("edit distances computed", 0);
    let mut board = t.table("registry", &registry, &["length gap", "letter gap", "distance"]);
    let verdict = check(proposed, &registry, limit, &mut board, t);
    if verdict.kind == "known" {
        t.set("verdict", "known");
        t.note(format!("{proposed} is in the registry: install it"));
    } else if let Some(nearest) = verdict.nearest {
        t.set("verdict", "likely typosquat");
        t.note(format!(
            "{proposed} is not in the registry, but {} is, {} edit{} away. Do not install it: this is what a typo, or \
             a package planted to catch one, looks like",
            registry[nearest],
            verdict.distance,
            if verdict.distance > 1 { "s" } else { "" }
        ));
    } else {
        t.set("verdict", "unknown name");
        t.note(format!(
            "{proposed} is not in the registry and is not within {limit} edits of any name in it: it may have been \
             made up. Do not install it without checking where the name came from"
        ));
    }
}
