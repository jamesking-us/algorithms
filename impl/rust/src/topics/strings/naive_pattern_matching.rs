//! Naive pattern matching: try the pattern at every position of the text, one after another.

use algoviz::prelude::*;

fn joined(positions: &[usize]) -> String {
    positions
        .iter()
        .map(|position| position.to_string())
        .collect::<Vec<_>>()
        .join(", ")
}

/// Every position of the text at which the pattern occurs.
fn find_all(text: &TracedText, pattern: &TracedText, t: &Tracer) -> Vec<usize> {
    let n = text.size();
    let m = pattern.size();
    let mut found = Vec::new();
    let mut start = 0;
    while start + m <= n {
        pattern.align(text, start);
        let mut matched = 0;
        while matched < m && text.equal(start + matched, pattern, matched) {
            matched += 1;
        }
        if matched == m {
            found.push(start);
            for i in start..start + m {
                text.mark(i, "done");
            }
            t.set("matches", joined(&found));
        }
        start += 1;
    }
    found
}

pub fn run(input: &Json, t: &Tracer) {
    let text = t.text("text", input["text"].as_str());
    let pattern = t.text("pattern", input["pattern"].as_str());
    let found = find_all(&text, &pattern, t);
    if found.is_empty() {
        t.note("The pattern does not occur in the text");
    }
}
