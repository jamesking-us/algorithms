//! Three-way merge: two people (or two agents) each changed their own copy of a file, and the version
//! both started from, the base, is still known. Line each copy up with the base, then walk the three
//! together. Where all three agree the line is kept. Between such lines lies a region that someone changed:
//! if only one side changed it, take that side; if both made the same change, take it once; if they differ,
//! it is a conflict that the merge cannot decide. Every letter here stands for one line of the file.

use algoviz::prelude::*;

/// Line `side` up with `base` along a longest common subsequence. Return, for each line of the base, the
/// line of `side` it is matched with, or -1 if the side changed or deleted it.
fn align(base: &[u8], side: &[u8]) -> Vec<i64> {
    let n = base.len();
    let m = side.len();
    // longest[i][j]: the most lines base[i:] and side[j:] share
    let mut longest = vec![vec![0i64; m + 1]; n + 1];
    for i in (0..n).rev() {
        for j in (0..m).rev() {
            if base[i] == side[j] {
                longest[i][j] = longest[i + 1][j + 1] + 1;
            } else {
                longest[i][j] = longest[i + 1][j].max(longest[i][j + 1]);
            }
        }
    }
    let mut matched = vec![-1i64; n];
    let mut i = 0;
    let mut j = 0;
    while i < n && j < m {
        if base[i] == side[j] {
            matched[i] = j as i64;
            i += 1;
            j += 1;
        } else if longest[i + 1][j] >= longest[i][j + 1] {
            i += 1;
        } else {
            j += 1;
        }
    }
    matched
}

/// A region as it is named in a caption.
fn show(lines: &str) -> &str {
    if lines.is_empty() { "nothing" } else { lines }
}

/// Merge the changes of both sides into `merged`. Return the number of conflicts.
fn merge(base: &TracedText, ours: &TracedText, theirs: &TracedText, merged: &mut TracedText, t: &Tracer) -> i64 {
    let base_lines = base.as_str().to_string();
    let our_lines = ours.as_str().to_string();
    let their_lines = theirs.as_str().to_string();
    let in_ours = align(base_lines.as_bytes(), our_lines.as_bytes());
    let in_theirs = align(base_lines.as_bytes(), their_lines.as_bytes());
    let n = base.size() as i64;
    let at = |i: i64| i as usize;
    for i in 0..n {
        // a base line that both sides kept is stable: the walk synchronises on these
        if in_ours[at(i)] >= 0 && in_theirs[at(i)] >= 0 {
            base.mark(i, "visited");
            ours.mark(in_ours[at(i)], "visited");
            theirs.mark(in_theirs[at(i)], "visited");
        }
    }
    let mut conflicts = 0;
    let mut b: i64 = 0; // how far the walk has come in the base, in ours and in theirs
    let mut o: i64 = 0;
    let mut th: i64 = 0;
    while b < n || o < ours.size() as i64 || th < theirs.size() as i64 {
        // The region runs up to the next stable line; if that line is next in all three, the region is
        // instead the run of stable lines that starts there.
        let mut end = b;
        while end < n && (in_ours[at(end)] < 0 || in_theirs[at(end)] < 0) {
            end += 1;
        }
        let mut our_end = if end < n { in_ours[at(end)] } else { ours.size() as i64 };
        let mut their_end = if end < n { in_theirs[at(end)] } else { theirs.size() as i64 };
        let stable = end == b && our_end == o && their_end == th;
        if stable {
            while end < n && in_ours[at(end)] == our_end && in_theirs[at(end)] == their_end {
                end += 1;
                our_end += 1;
                their_end += 1;
            }
        }
        base.range("region", b, end - 1);
        ours.range("region", o, our_end - 1);
        theirs.range("region", th, their_end - 1);
        let was = &base_lines[at(b)..at(end)];
        let mine = &our_lines[at(o)..at(our_end)];
        let yours = &their_lines[at(th)..at(their_end)];
        let mut taken = was.to_string(); // what goes into the merged file for this region
        let mut state = "";
        if stable {
            // nothing changed here
        } else if mine == yours {
            taken = mine.to_string();
            state = "done";
            t.note(format!("Both sides turned {} into {}: the same change, taken once", show(was), show(mine)));
        } else if mine == was {
            taken = yours.to_string();
            state = "path";
            t.note(format!("Only theirs changed this region, {} into {}: take theirs", show(was), show(yours)));
        } else if yours == was {
            taken = mine.to_string();
            state = "frontier";
            t.note(format!("Only ours changed this region, {} into {}: take ours", show(was), show(mine)));
        } else {
            conflicts += 1;
            taken = format!("<{mine}|{yours}>");
            state = "target";
            t.set("conflicts", conflicts);
            t.note(format!(
                "Conflict: the base had {}, ours has {} and theirs has {}. Both are written out between markers for \
                 someone to choose",
                show(was),
                show(mine),
                show(yours)
            ));
        }
        let start = merged.size();
        if !taken.is_empty() {
            merged.append(&taken);
        }
        if !state.is_empty() {
            for k in start..merged.size() {
                merged.mark(k, state);
            }
        }
        b = end;
        o = our_end;
        th = their_end;
    }
    base.range("region", 0, -1);
    ours.range("region", 0, -1);
    theirs.range("region", 0, -1);
    conflicts
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("visited", "Stable: the same line in all three");
    t.legend("frontier", "Taken from ours");
    t.legend("path", "Taken from theirs");
    t.legend("done", "Same change on both sides");
    t.legend("target", "Conflict");
    let ours = t.text("ours", input["ours"].as_str());
    let base = t.text("base", input["base"].as_str());
    let theirs = t.text("theirs", input["theirs"].as_str());
    let mut merged = t.text("merged", "");
    t.set("conflicts", 0);
    let conflicts = merge(&base, &ours, &theirs, &mut merged, t);
    if conflicts == 0 {
        t.note(format!("A clean merge: {} holds every change from both sides", merged.as_str()));
    } else {
        t.note(format!(
            "The merge stops with {conflicts} conflict{} left to resolve by hand",
            if conflicts > 1 { "s" } else { "" }
        ));
    }
}
