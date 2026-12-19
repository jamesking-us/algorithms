//! Trigram index for code search: to find a string in many files without reading them all, index every
//! file by the three-character pieces (trigrams) it contains. Each trigram has a posting list: the files it
//! occurs in. A file that contains the query must contain every trigram of the query, so intersecting those
//! posting lists gives the only files that can match. They are candidates, not answers: each is then read
//! to confirm, because the trigrams may all be there without being next to each other.

use std::collections::BTreeMap;

use algoviz::prelude::*;

type Index = BTreeMap<String, Vec<usize>>;

/// The distinct three-character pieces of a text, in order of first appearance.
fn trigrams(text: &str) -> Vec<String> {
    let mut found: Vec<String> = Vec::new();
    let mut i = 0;
    while i + 3 <= text.len() {
        let piece = text[i..i + 3].to_string();
        if !found.contains(&piece) {
            found.push(piece);
        }
        i += 1;
    }
    found
}

/// The posting list of every trigram: the numbers of the files that contain it, ascending.
fn build_index(contents: &[String]) -> Index {
    let mut index = Index::new();
    for file in 0..contents.len() {
        for piece in trigrams(&contents[file]) {
            index.entry(piece).or_default().push(file);
        }
    }
    index
}

/// The numbers in both of two ascending lists, found by walking the two together.
fn intersect(a: &[usize], b: &[usize]) -> Vec<usize> {
    let mut both = Vec::new();
    let mut i = 0;
    let mut j = 0;
    while i < a.len() && j < b.len() {
        if a[i] == b[j] {
            both.push(a[i]);
            i += 1;
            j += 1;
        } else if a[i] < b[j] {
            i += 1;
        } else {
            j += 1;
        }
    }
    both
}

/// Find the files that contain the query. Return the candidates the index gives and, of those, the
/// files that really match.
fn search(
    query: &str,
    contents: &[String],
    index: &Index,
    lists: &mut TracedGrid,
    files: &mut TracedGrid,
    t: &Tracer,
) -> (Vec<usize>, Vec<usize>) {
    let mut candidates: Vec<usize> = (0..contents.len()).collect(); // without a trigram to look up, every file is a candidate
    t.set("candidates", candidates.len());
    for piece in trigrams(query) {
        let row = lists.add_labelled_row(&format!("\"{piece}\""));
        let posting: Vec<usize> = index.get(&piece).cloned().unwrap_or_default();
        for &file in &posting {
            lists.set_text(row, file, "x");
        }
        candidates = intersect(&candidates, &posting);
        for &file in &candidates {
            lists.mark(row, file, "frontier");
        }
        t.set("candidates", candidates.len());
        if candidates.is_empty() {
            break; // no file has every trigram so far: nothing can match
        }
    }
    let mut matches = Vec::new();
    let mut scanned = 0;
    t.set("files read", scanned);
    for &file in &candidates {
        // confirm each candidate by reading it
        files.mark(file, 0, "active");
        scanned += 1;
        t.set("files read", scanned);
        if contents[file].contains(query) {
            matches.push(file);
            files.set_text(file, 0, "yes");
            files.mark(file, 0, "done");
        } else {
            files.set_text(file, 0, "no");
            files.mark(file, 0, "path");
        }
    }
    (candidates, matches)
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Still a candidate");
    t.legend("active", "Being read");
    t.legend("done", "Contains the query");
    t.legend("path", "Read for nothing");
    let names = input["names"].as_string_vec();
    let contents = input["contents"].as_string_vec();
    let query = input["query"].as_str();
    let index = build_index(&contents);
    t.set("query", format!("\"{query}\""));
    t.set("trigrams in the index", index.len());
    let rows: Vec<String> = (0..names.len()).map(|f| format!("{}: {}", names[f], contents[f])).collect();
    let mut files = t.table("files", &rows, &["match"]);
    let mut lists = t.table("posting lists", NO_LABELS, &names);
    if query.len() < 3 {
        t.note(
            "The query is shorter than three characters and so has no trigram: the index cannot rule out any file, \
             and every file must be read",
        );
    }
    let (candidates, matches) = search(query, &contents, &index, &mut lists, &mut files, t);
    if query.len() >= 3 && matches.len() < candidates.len() {
        t.note(format!(
            "{} of the {} candidates had every trigram of the query but not the query: the trigrams were there, just \
             not side by side",
            candidates.len() - matches.len(),
            candidates.len()
        ));
    }
    t.note(format!("{} of {} files match, found by reading {} of them", matches.len(), names.len(), candidates.len()));
}
