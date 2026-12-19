//! Wildcard matching: does a pattern with ? (any one character) and * (any run of characters) match the whole text?
//!
//! Two ways: a table of every prefix of the pattern against every prefix of the text, or one pass
//! with two pointers that backs up to the last * whenever the characters disagree.

use algoviz::prelude::*;

/// An empty label, then one label per character.
fn labels(s: &str) -> Vec<String> {
    let mut out = vec![String::new()];
    out.extend(s.chars().map(|ch| ch.to_string()));
    out
}

/// Follow one way the pattern matches back from the corner, marking the cells it passes through.
fn trace_back(table: &TracedGrid, pattern: &TracedText, text: &TracedText) {
    let mut i = pattern.size() as i64;
    let mut j = text.size() as i64;
    table.mark(i, j, "path");
    while i > 0 || j > 0 {
        if i > 0 && pattern.peek(i - 1) == '*' {
            if j > 0 && table.value(i, j - 1) == 1 {
                text.mark(j - 1, "visited"); // swallowed by the *
                j -= 1;
            } else {
                i -= 1;
            }
        } else {
            text.mark(j - 1, "done"); // matched by a letter or a ?
            i -= 1;
            j -= 1;
        }
        table.mark(i, j, "path");
    }
}

/// Row i, column j of the table is 1 if the first i characters of the pattern match the first j of the text.
fn match_table(text: &TracedText, pattern: &TracedText, t: &Tracer) -> bool {
    let n = text.size();
    let m = pattern.size();
    let mut table = t.table("matches", &labels(pattern.as_str()), &labels(text.as_str()));
    table.set(0, 0, 1); // the empty pattern matches the empty text
    for j in 1..=n {
        table.set(0, j, 0); // and nothing longer
    }
    for i in 1..=m {
        let p = pattern.get(i - 1);
        for j in 0..=n {
            let value;
            if p == '*' {
                // The * matches nothing (the row above), or one more character than it did to the left.
                let above = table.get(i - 1, j);
                if above == 1 {
                    value = 1;
                } else if j > 0 {
                    value = table.get(i, j - 1);
                } else {
                    value = 0;
                }
            } else if j == 0 {
                value = 0; // a ? or a letter needs a character
            } else if p == '?' || text.equal(j - 1, pattern, i - 1) {
                value = table.get(i - 1, j - 1); // this character matches: the rest must match without it
            } else {
                value = 0;
            }
            table.set(i, j, value);
        }
    }
    let matched = table.value(m, n) == 1;
    if matched {
        trace_back(&table, pattern, text);
    } else {
        table.mark(m, n, "rejected");
    }
    matched
}

/// Match characters left to right. On a mismatch, let the last * swallow one more character and retry after it.
fn match_greedy(text: &TracedText, pattern: &TracedText, t: &Tracer) -> bool {
    let n = text.size() as i64;
    let m = pattern.size() as i64;
    let mut i = 0; // the next character of the text
    let mut j = 0; // the next character of the pattern
    let mut star: i64 = -1; // where the last * seen in the pattern is, or -1
    let mut star_from = 0; // where in the text that * begins
    let mut resume = 0; // where in the text the pattern after the * starts: the * swallowed the characters between
    while i < n {
        text.pointer("i", i);
        pattern.pointer("j", j);
        let p = if j < m { pattern.get(j) } else { '\0' };
        if p == '*' {
            if resume > star_from {
                text.range("star span", 0, -1); // the earlier * is settled
            }
            star = j; // try the * on nothing first
            star_from = i;
            resume = i;
            pattern.pointer("star", star);
            j += 1;
        } else if p != '\0' && (p == '?' || text.equal(i, pattern, j)) {
            i += 1;
            j += 1;
        } else if star >= 0 {
            // Back up: the last * swallows one more character, and the pattern after it starts again there.
            resume += 1;
            text.range("star span", star_from, resume - 1);
            i = resume;
            j = star + 1;
        } else {
            t.note(format!("Text position {i} cannot be matched and there is no * to fall back on"));
            break;
        }
    }
    if i == n {
        while j < m && pattern.get(j) == '*' {
            j += 1; // a * left at the end matches nothing
        }
    }
    text.pointer("i", -1);
    pattern.pointer("j", if j < m { j } else { -1 });
    i == n && j == m
}

pub fn run(input: &Json, t: &Tracer) {
    let text = t.text("text", input["text"].as_str());
    let pattern = t.text("pattern", input["pattern"].as_str());
    let matched = if input["method"].as_str() == "table" {
        t.legend("visited", "Swallowed by *");
        t.legend("done", "Matched");
        match_table(&text, &pattern, t)
    } else {
        match_greedy(&text, &pattern, t)
    };
    t.set("match", if matched { "yes" } else { "no" });
}
