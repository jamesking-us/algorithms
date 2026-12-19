//! Edit formats, search and replace: an agent changes a file by naming a piece of text that is in
//! it and the text to put in its place. The edit is applied only if the search text occurs exactly
//! once: no match means the file is not what the agent thinks it is, and two matches leave it unclear
//! which one was meant.
//!
//! No language model runs here: the edits are scripted, where a real agent's model would write them.

use algoviz::prelude::*;

struct Edit {
    search: String,
    replace: String,
}

/// Where the search text occurs in the file. Stops at the second match: two is already too many.
fn find_matches(file: &TracedText, search: &TracedText) -> Vec<usize> {
    let n = file.size() as i64;
    let m = search.size();
    let mut matches = Vec::new();
    let mut start = 0;
    while start <= n - m as i64 {
        let at = start as usize;
        search.align(file, at);
        let mut matched = 0;
        while matched < m && file.equal(at + matched, search, matched) {
            matched += 1;
        }
        if matched == m {
            matches.push(at);
            if matches.len() == 2 {
                break;
            }
        }
        start += 1;
    }
    matches
}

/// Replace the one occurrence of the search text. Return where it matched (at most two places are
/// reported); the file changes only if that is exactly one place.
fn apply_edit(file: &mut TracedText, search: &TracedText, replacement: &str) -> Vec<usize> {
    let matches = find_matches(file, search);
    if matches.len() == 1 {
        let at = matches[0];
        search.align(file, at);
        file.splice(at, search.size(), replacement);
        for i in at..at + replacement.len() {
            file.mark(i, "done");
        }
    }
    matches
}

/// Apply the edits one after another, each to the file the earlier ones left. Return the number of
/// matches each edit found (2 stands for two or more).
fn apply_all(file: &mut TracedText, edits: &[Edit], t: &Tracer) -> Vec<usize> {
    let mut search = t.text("search", "");
    let mut replace = t.text("replace", "");
    let mut counts: Vec<usize> = Vec::new();
    let mut applied = 0;
    for (k, edit) in edits.iter().enumerate() {
        if counts.last() == Some(&2) {
            file.range("first match", 0, -1); // the refused edit's two matches are no longer shown
            file.range("second match", 0, -1);
        }
        search.splice(0, search.size(), &edit.search);
        replace.splice(0, replace.size(), &edit.replace);
        let matches = apply_edit(file, &search, &edit.replace);
        let name = format!("edit {}", k + 1);
        if matches.len() == 1 {
            applied += 1;
            t.set(&name, format!("applied at position {}", matches[0]));
        } else if matches.is_empty() {
            t.set(&name, "refused, no match");
            t.note(format!(
                "Edit {}: the search text is nowhere in the file. The file is not what the edit was written against, \
                 so the edit is refused and nothing changes",
                k + 1
            ));
        } else {
            file.range("first match", matches[0] as i64, (matches[0] + search.size()) as i64 - 1);
            file.range("second match", matches[1] as i64, (matches[1] + search.size()) as i64 - 1);
            t.set(&name, "refused, more than one match");
            t.note(format!(
                "Edit {}: the search text matches at position {} and again at {}, and nothing says which was meant. \
                 The edit is refused and nothing changes",
                k + 1,
                matches[0],
                matches[1]
            ));
        }
        counts.push(matches.len());
        t.set("edits applied", format!("{applied} of {}", k + 1));
    }
    counts
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Replaced");
    let mut file = t.text("file", input["file"].as_str());
    let edits: Vec<Edit> = input["edits"]
        .as_array()
        .iter()
        .map(|item| Edit { search: item["search"].as_str().to_string(), replace: item["replace"].as_str().to_string() })
        .collect();
    apply_all(&mut file, &edits, t);
}
