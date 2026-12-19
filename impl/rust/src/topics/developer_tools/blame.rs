//! Line blame: for every line of a file as it is now, find the commit that introduced it. Walk the
//! history backwards. At each commit, line the file up with its parent's version: a line that the parent
//! already has is passed on to the parent, at whatever position it has there, and a line with no partner
//! was introduced by this commit and is settled. A commit can be ignored, as one that only reformats: the
//! lines it changed are then passed on by position, so the blame falls on whoever wrote them before.

use algoviz::prelude::*;

fn at(i: i64) -> usize {
    i as usize
}

fn count(lines: &[String]) -> i64 {
    lines.len() as i64
}

/// Line `fresh` up with `old` along a longest common subsequence. Return, for each line of `fresh`, the
/// line of `old` it is matched with, or -1 if it is not in `old`.
fn align(old: &[String], fresh: &[String]) -> Vec<i64> {
    let n = old.len();
    let m = fresh.len();
    // longest[i][j]: the most lines old[i:] and fresh[j:] share
    let mut longest = vec![vec![0i64; m + 1]; n + 1];
    for i in (0..n).rev() {
        for j in (0..m).rev() {
            if old[i] == fresh[j] {
                longest[i][j] = longest[i + 1][j + 1] + 1;
            } else {
                longest[i][j] = longest[i + 1][j].max(longest[i][j + 1]);
            }
        }
    }
    let mut matched = vec![-1i64; m];
    let mut i = 0;
    let mut j = 0;
    while i < n && j < m {
        if old[i] == fresh[j] {
            matched[j] = i as i64;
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

/// For an ignored commit: where a run of lines replaced a run of the same length, pair them off in order,
/// so that each changed line leads to the line it was before. Other runs stay unmatched.
fn by_position(matched: &[i64], old_count: i64) -> Vec<i64> {
    let mut paired = matched.to_vec();
    let size = matched.len() as i64;
    let mut before = -1; // the last old line matched so far
    let mut j = 0;
    while j < size {
        if matched[at(j)] >= 0 {
            before = matched[at(j)];
            j += 1;
            continue;
        }
        let mut end = j;
        while end < size && matched[at(end)] < 0 {
            end += 1;
        }
        let after = if end < size { matched[at(end)] } else { old_count };
        if after - before - 1 == end - j {
            for k in j..end {
                paired[at(k)] = before + 1 + (k - j);
            }
        }
        j = end;
    }
    paired
}

/// Return, for each line of the last version, the number of the commit that introduced it.
fn blame(versions: &[Vec<String>], names: &[String], ignored: &[bool], table: &mut TracedGrid, t: &Tracer) -> Vec<i64> {
    let last = versions.len() as i64 - 1;
    let lines = count(&versions[at(last)]);
    let mut place: Vec<i64> = (0..lines).collect(); // where each line is in the version being looked at, or -1 once it is settled
    let mut owner = vec![-1i64; at(lines)];
    let mut unsettled = lines;
    let mut c = last;
    while c >= 0 {
        if unsettled == 0 {
            break;
        }
        t.set("commit", names[at(c)].as_str());
        let mut matched = Vec::new(); // for each line of this version, its line in the parent's version, or -1
        let mut through = Vec::new(); // the same, after pairing off what an ignored commit changed
        if c > 0 {
            matched = align(&versions[at(c - 1)], &versions[at(c)]);
            through = if ignored[at(c)] { by_position(&matched, count(&versions[at(c - 1)])) } else { matched.clone() };
            let same = matched.iter().filter(|&&line| line >= 0).count() as i64;
            t.note(format!(
                "The diff of {} against {}: {same} lines kept, {} added, {} removed{}",
                names[at(c)],
                names[at(c - 1)],
                matched.len() as i64 - same,
                count(&versions[at(c - 1)]) - same,
                if ignored[at(c)] { ". This commit is ignored" } else { "" }
            ));
        }
        for row in 0..lines {
            if place[at(row)] < 0 {
                continue;
            }
            table.set(row, c, place[at(row)] + 1);
            if c > 0 && through[at(place[at(row)])] >= 0 {
                table.mark(row, c, if matched[at(place[at(row)])] >= 0 { "frontier" } else { "visited" });
                place[at(row)] = through[at(place[at(row)])]; // the parent has this line: the question passes to the parent
            } else {
                table.mark(row, c, "done"); // no earlier version has it: this commit introduced the line
                owner[at(row)] = c;
                place[at(row)] = -1;
                unsettled -= 1;
            }
        }
        t.set("lines not settled", unsettled);
        c -= 1;
    }
    owner
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "The parent has this line too: look there");
    t.legend("done", "Introduced here: this commit is blamed");
    t.legend("visited", "Changed by an ignored commit: passed on by position");
    let mut names = Vec::new();
    let mut versions = Vec::new();
    for commit in input["commits"].as_array() {
        names.push(commit["name"].as_str().to_string());
        versions.push(commit["lines"].as_string_vec());
    }
    let mut ignored = vec![false; names.len()];
    let mut any_ignored = false;
    for name in input["ignore"].as_array() {
        for c in 0..names.len() {
            if names[c] == name.as_str() {
                ignored[c] = true;
                any_ignored = true;
            }
        }
    }
    let mut table = t.table("history of each line", &versions[versions.len() - 1], &names);
    let owner = blame(&versions, &names, &ignored, &mut table, t);
    let mut counts = vec![0i64; names.len()];
    for &c in &owner {
        counts[at(c)] += 1;
    }
    let mut tally = String::new();
    let mut skipped = String::new();
    for c in 0..names.len() {
        if counts[c] > 0 {
            if !tally.is_empty() {
                tally += ", ";
            }
            tally += &format!("{} {}", names[c], counts[c]);
        }
        if ignored[c] {
            if !skipped.is_empty() {
                skipped += ", ";
            }
            skipped += &names[c];
        }
    }
    if any_ignored {
        t.note(format!(
            "With {skipped} ignored, the lines it only changed lead back to the commits that wrote them. Lines \
             blamed: {tally}"
        ));
    } else {
        t.note(format!(
            "Lines blamed: {tally}. Each line is blamed on the last commit that changed it, whatever the change was"
        ));
    }
}
