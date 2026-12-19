//! Chunking text for retrieval: cut a document into pieces small enough to index and retrieve one at
//! a time, either every fixed number of tokens with an overlap, or at paragraph and sentence ends up to a
//! size limit. A token here is a whitespace-separated word.

use algoviz::prelude::*;

// The two rows above the chunks.
const ENDS: usize = 0;
const FACT: usize = 1;

type Span = (usize, usize); // a first and a last token

/// The whitespace-separated words of a text.
fn split_words(text: &str) -> Vec<String> {
    let mut found = Vec::new();
    let mut word = String::new();
    for ch in text.chars() {
        if ch != ' ' {
            word.push(ch);
        } else if !word.is_empty() {
            found.push(word.clone());
            word.clear();
        }
    }
    if !word.is_empty() {
        found.push(word);
    }
    found
}

/// Chunks of `size` tokens, each starting `size - overlap` tokens after the one before.
///
/// A chunk is returned as its first and last token. The last chunk may be shorter.
fn fixed_chunks(table: &mut TracedGrid, count: usize, size: usize, overlap: usize) -> Vec<Span> {
    let mut chunks = Vec::new();
    let step = size - overlap;
    let mut start = 0;
    while start < count {
        let end = (start + size).min(count) - 1;
        let row = table.add_labelled_row(&format!("fixed {}", chunks.len() + 1));
        for k in start..=end {
            table.set(row, k, k - start + 1); // the chunk takes one more token
        }
        chunks.push((start, end));
        if end == count - 1 {
            break;
        }
        start += step;
    }
    chunks
}

/// The best token to end a chunk on, among tokens start..reach.
///
/// That is the last one that ends a paragraph; failing that, the last one that ends a sentence;
/// failing that, `reach` itself, which cuts a sentence in two.
fn last_break(sentence_end: &[bool], paragraph_end: &[bool], start: usize, reach: usize) -> usize {
    if reach == sentence_end.len() - 1 {
        return reach; // the rest of the document fits
    }
    for k in (start..=reach).rev() {
        if paragraph_end[k] {
            return k;
        }
    }
    for k in (start..=reach).rev() {
        if sentence_end[k] {
            return k;
        }
    }
    reach
}

/// Chunks of at most `limit` tokens that end at a paragraph or sentence end wherever one is in reach.
fn boundary_chunks(table: &mut TracedGrid, sentence_end: &[bool], paragraph_end: &[bool], limit: usize) -> Vec<Span> {
    let mut chunks = Vec::new();
    let count = sentence_end.len();
    let mut start = 0;
    while start < count {
        let reach = (start + limit).min(count) - 1;
        let row = table.add_labelled_row(&format!("boundary {}", chunks.len() + 1));
        for k in start..=reach {
            table.set(row, k, k - start + 1); // take as many tokens as the limit allows
        }
        let end = last_break(sentence_end, paragraph_end, start, reach);
        for k in (end + 1..=reach).rev() {
            table.clear(row, k); // then give back the tokens after the break
        }
        chunks.push((start, end));
        start = end + 1;
    }
    chunks
}

/// The first and last token of the first place the phrase's words occur in a row, or nothing.
fn find_phrase(words: &[String], phrase: &[String]) -> Option<Span> {
    let length = phrase.len();
    let mut first = 0;
    while first + length <= words.len() {
        let mut matched = 0;
        while matched < length && words[first + matched] == phrase[matched] {
            matched += 1;
        }
        if matched == length && matched > 0 {
            return Some((first, first + matched - 1));
        }
        first += 1;
    }
    None
}

/// The first chunk that contains tokens first..last entirely, or none if every chunk misses some.
fn holder(chunks: &[Span], first: usize, last: usize) -> Option<usize> {
    chunks.iter().position(|&(a, b)| a <= first && last <= b)
}

/// Say which chunks hold the fact, whole or in part. The chunks' rows start at row `top`.
fn report(t: &Tracer, table: &mut TracedGrid, method: &str, top: usize, chunks: &[Span], fact: Option<Span>) {
    let Some((fact_first, fact_last)) = fact else {
        return;
    };
    let held = table.cols() - 1;
    for (c, &(first, last)) in chunks.iter().enumerate() {
        if first <= fact_first && fact_last <= last {
            table.set_text(top + c, held, "all");
            table.mark(top + c, held, "done");
        } else if first <= fact_last && fact_first <= last {
            table.set_text(top + c, held, "part");
            table.mark(top + c, held, "rejected");
        }
    }
    if let Some(whole) = holder(chunks, fact_first, fact_last) {
        t.note(format!("The chunk {} {} holds the whole fact", method, whole + 1));
    } else {
        t.note(format!("The fact is cut: no {method} chunk holds all of it"));
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut words: Vec<String> = Vec::new();
    let mut paragraph_end: Vec<bool> = Vec::new();
    for paragraph in input["paragraphs"].as_array() {
        for word in split_words(paragraph.as_str()) {
            words.push(word);
            paragraph_end.push(false);
        }
        if let Some(last) = paragraph_end.last_mut() {
            *last = true;
        }
    }
    let count = words.len();
    let mut sentence_end = Vec::new();
    for word in &words {
        let last = word.as_bytes()[word.len() - 1];
        sentence_end.push(last == b'.' || last == b'!' || last == b'?');
    }
    let fact = find_phrase(&words, &split_words(input["fact"].as_str()));

    let mut columns = words.clone();
    columns.push("fact held".to_string());
    let mut table = t.table("chunks", &["ends", "fact"], &columns);
    t.legend("target", "The fact");
    t.legend("done", "Holds the whole fact");
    t.legend("rejected", "Holds part of the fact");
    t.set("tokens", count);
    for k in 0..count {
        if paragraph_end[k] {
            table.set_text(ENDS, k, "P");
        } else if sentence_end[k] {
            table.set_text(ENDS, k, "S");
        }
    }
    if let Some((first, last)) = fact {
        for k in first..=last {
            table.mark(FACT, k, "target");
        }
    }

    let size = input["size"].as_usize();
    let overlap = input["overlap"].as_usize();
    t.set("size", size);
    t.set("overlap", overlap);
    let chunks = fixed_chunks(&mut table, count, size, overlap);
    report(t, &mut table, "fixed", 2, &chunks, fact);

    let limit = input["limit"].as_usize();
    t.set("limit", limit);
    let top = table.rows();
    let chunks = boundary_chunks(&mut table, &sentence_end, &paragraph_end, limit);
    report(t, &mut table, "boundary", top, &chunks, fact);
}
