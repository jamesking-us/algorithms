//! Word break: can a string be split into dictionary words? Decide it for every prefix, shortest first.

use algoviz::prelude::*;

/// Return dictionary words that, written one after another, spell s, or nothing if no words do.
fn word_break(s: &str, words: &[String], t: &Tracer) -> Option<Vec<String>> {
    let n = s.len();
    let count = words.len();
    let text = t.text("text", s);
    // Row 0, column e: 1 if the first e characters split into words. Row k + 1: what words[k] says there.
    let mut row_labels = vec!["split".to_string()];
    row_labels.extend(words.iter().cloned());
    let mut col_labels = vec![String::new()];
    for ch in s.chars() {
        col_labels.push(ch.to_string());
    }
    let mut dp = t.table("dp", &row_labels, &col_labels);
    dp.set(0, 0, 1); // the empty prefix needs no words

    for end in 1..=n {
        let mut splits = 0;
        for k in 0..count {
            let word = &words[k];
            if word.len() > end {
                continue; // the word is longer than the prefix
            }
            let begin = end - word.len();
            text.range("word", begin, end - 1);
            if &s[begin..end] == word {
                let before = dp.get(0, begin); // can the text before this word be split?
                dp.set(k + 1, end, before);
                if before == 1 {
                    splits = 1;
                }
            }
        }
        dp.set(0, end, splits);
    }
    text.range("word", 1, 0);

    if dp.value(0, n) == 0 {
        t.note("No split into dictionary words covers the whole text");
        return None;
    }

    // Walk back from the end: a 1 in a word's row says that word can end the split there.
    let mut sentence = Vec::new();
    let mut end = n;
    dp.mark(0, end, "path");
    while end > 0 {
        let mut k = 0;
        while dp.value(k + 1, end) != 1 {
            k += 1;
        }
        dp.mark(k + 1, end, "path");
        let begin = end - words[k].len();
        text.range("word", begin, end - 1);
        sentence.push(words[k].clone());
        end = begin;
        dp.mark(0, end, "path");
    }
    text.range("word", 1, 0);
    sentence.reverse();
    let joined = sentence.join(" ");
    t.set("words", joined.as_str());
    Some(sentence)
}

pub fn run(input: &Json, t: &Tracer) {
    word_break(input["text"].as_str(), &input["words"].as_string_vec(), t);
}
