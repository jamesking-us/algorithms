//! Retrieval-augmented generation: split a small corpus into chunks, find the chunks that best match
//! a question, put them in the prompt within a token budget, and answer from the prompt. The "model" is
//! a scripted stand-in that can only copy a sentence it was given. A token is a whitespace-separated word.

use algoviz::prelude::*;

const OVERLAP: usize = 0;
const RANK: usize = 1;
const TOKENS: usize = 2;
const PROMPT: usize = 3;
const PIECE_TOKENS: usize = 0;
const TOTAL: usize = 1;
const SOURCE: usize = 0;
const CORRECT: usize = 1;
const STOPWORDS: [&str; 24] = [
    "a", "an", "the", "is", "are", "do", "does", "i", "my", "you", "your", "to", "of", "in", "on", "for", "and", "how",
    "what", "when", "can", "it", "be", "get",
];
const NO_ANSWER: &str = "I do not know.";

/// The words of a text in lower case, with punctuation taken off.
fn words(text: &str) -> Vec<String> {
    let mut found = Vec::new();
    let mut word = String::new();
    for ch in text.bytes() {
        if ch.is_ascii_uppercase() {
            word.push((ch + 32) as char);
        } else if ch.is_ascii_lowercase() || ch.is_ascii_digit() {
            word.push(ch as char);
        } else if ch == b' ' && !word.is_empty() {
            found.push(word.clone());
            word.clear();
        }
    }
    if !word.is_empty() {
        found.push(word);
    }
    found
}

/// How many whitespace-separated words the text has.
fn token_count(text: &str) -> i64 {
    let mut count = 0;
    let mut inside = false;
    for ch in text.bytes() {
        if ch != b' ' && !inside {
            count += 1;
        }
        inside = ch != b' ';
    }
    count
}

/// One chunk per sentence: the text up to and including each full stop, question mark or exclamation mark.
fn split_into_chunks(documents: &[String]) -> Vec<String> {
    let mut chunks = Vec::new();
    for document in documents {
        let mut sentence = String::new();
        for ch in document.chars() {
            if ch == ' ' && sentence.is_empty() {
                continue;
            }
            sentence.push(ch);
            if ch == '.' || ch == '?' || ch == '!' {
                chunks.push(sentence.clone());
                sentence.clear();
            }
        }
        if !sentence.is_empty() {
            chunks.push(sentence);
        }
    }
    chunks
}

/// How many different words of the question, stopwords aside, occur in the text.
fn overlap(question: &[String], text: &str) -> i64 {
    let text_words = words(text);
    let mut counted: Vec<&String> = Vec::new();
    for word in question {
        if !STOPWORDS.contains(&word.as_str()) && !counted.contains(&word) && text_words.contains(word) {
            counted.push(word);
        }
    }
    counted.len() as i64
}

/// Do the words of the phrase occur in the text, in a row?
fn contains(text: &str, phrase: &str) -> bool {
    let haystack = words(text);
    let needle = words(phrase);
    if needle.is_empty() {
        return false;
    }
    let mut start = 0;
    while start + needle.len() <= haystack.len() {
        if haystack[start..start + needle.len()] == needle[..] {
            return true;
        }
        start += 1;
    }
    false
}

/// The k chunks that share most words with the question, best first. Chunks that share none are left out.
fn retrieve(table: &mut TracedGrid, question: &[String], chunks: &[String], k: usize) -> Vec<usize> {
    let mut scores = Vec::new();
    let mut ranked: Vec<usize> = Vec::new();
    for (c, chunk) in chunks.iter().enumerate() {
        scores.push(overlap(question, chunk));
        table.set(c, OVERLAP, scores[c]);
        if scores[c] == 0 {
            continue;
        }
        let mut place = ranked.len();
        while place > 0 && scores[c] > scores[ranked[place - 1]] {
            place -= 1;
        }
        if place < k {
            ranked.insert(place, c);
            if ranked.len() > k {
                ranked.pop();
            }
        }
    }
    for (position, &c) in ranked.iter().enumerate() {
        table.set(c, RANK, position + 1);
        table.mark(c, RANK, "frontier");
    }
    ranked
}

/// Build the prompt: instructions, then retrieved chunks best first while they fit, then the question.
///
/// The instructions and the question always go in, so their tokens are set aside first. A chunk
/// goes in whole or not at all. Returns the chunks that went in.
#[allow(clippy::too_many_arguments)]
fn assemble(
    t: &Tracer,
    table: &mut TracedGrid,
    prompt: &mut TracedGrid,
    instructions: &str,
    question: &str,
    chunks: &[String],
    ranked: &[usize],
    budget: i64,
) -> Vec<usize> {
    let mut used = token_count(instructions);
    let mut row = prompt.add_labelled_row("instructions");
    prompt.set(row, PIECE_TOKENS, used);
    prompt.set(row, TOTAL, used);
    let mut room = budget - used - token_count(question);
    t.set("room for chunks", room);
    let mut included = Vec::new();
    for &c in ranked {
        let cost = token_count(&chunks[c]);
        table.set(c, TOKENS, cost);
        if cost > room {
            table.set_text(c, PROMPT, "out");
            table.mark(c, PROMPT, "rejected");
            continue;
        }
        room -= cost;
        used += cost;
        included.push(c);
        table.set_text(c, PROMPT, "in");
        table.mark(c, PROMPT, "done");
        row = prompt.add_labelled_row(&format!("C{}", c + 1));
        prompt.set(row, PIECE_TOKENS, cost);
        prompt.set(row, TOTAL, used);
        t.set("room for chunks", room);
    }
    used += token_count(question);
    row = prompt.add_labelled_row("question");
    prompt.set(row, PIECE_TOKENS, token_count(question));
    prompt.set(row, TOTAL, used);
    included
}

/// The stand-in for a language model. It knows nothing of its own: it picks the context sentence
/// that shares most words with the question, to copy out as its answer. Returns none if no sentence shares any.
fn scripted_model(context: &[String], question: &str) -> Option<usize> {
    let asked = words(question);
    let mut best = None;
    let mut best_score = 0;
    for (i, sentence) in context.iter().enumerate() {
        let score = overlap(&asked, sentence);
        if score > best_score {
            best = Some(i);
            best_score = score;
        }
    }
    best
}

pub fn run(input: &Json, t: &Tracer) {
    let question = input["question"].as_str();
    let expected = input["expected"].as_str();
    let documents = input["documents"].as_string_vec();
    let chunks = split_into_chunks(&documents);
    let count = chunks.len();
    t.legend("target", "Holds the answer");
    t.legend("frontier", "Retrieved");
    t.legend("done", "In the prompt");
    t.legend("rejected", "Left out: no room");
    t.legend("path", "Copied as the reply");
    let mut rows = Vec::new();
    for (c, chunk) in chunks.iter().enumerate() {
        rows.push(format!("C{}: {}", c + 1, chunk));
    }
    let mut table = t.table("chunks", &rows, &["overlap", "rank", "tokens", "prompt"]);
    let mut prompt = t.table("prompt", NO_LABELS, &["tokens", "total"]);
    let k = input["k"].as_usize();
    let budget = input["budget"].as_i64();
    t.set("question", question);
    t.set("k", k);
    t.set("token budget", budget);

    // Only the checker knows where the answer is; retrieval and the stand-in do not.
    let mut needed: Option<usize> = None;
    for c in 0..count {
        if needed.is_none() && contains(&chunks[c], expected) {
            needed = Some(c);
            table.mark(c, OVERLAP, "target");
        }
    }

    let ranked = retrieve(&mut table, &words(question), &chunks, k);
    let included =
        assemble(t, &mut table, &mut prompt, input["instructions"].as_str(), question, &chunks, &ranked, budget);

    let mut context = Vec::new();
    for &c in &included {
        context.push(chunks[c].clone());
    }
    let choice = scripted_model(&context, question);
    let reply = match choice {
        None => NO_ANSWER,
        Some(i) => chunks[included[i]].as_str(),
    };
    let mut answer = t.table("reply", NO_LABELS, &["source", "correct"]);
    let row = answer.add_labelled_row(reply);
    if let Some(i) = choice {
        answer.set_text(row, SOURCE, &format!("C{}", included[i] + 1));
        table.mark(included[i], PROMPT, "path");
    } else {
        answer.set_text(row, SOURCE, "-");
    }
    let correct = choice.is_some() && contains(reply, expected);
    answer.set_text(row, CORRECT, if correct { "yes" } else { "no" });
    if correct {
        answer.mark(row, CORRECT, "target");
    }

    let name = format!("C{}", needed.map_or(0, |c| c + 1));
    if correct {
        t.note(format!(
            "Grounded: the reply is copied from C{}, which is in the prompt and holds the fact",
            included[choice.unwrap()] + 1
        ));
    } else if let Some(needed) = needed {
        if !ranked.contains(&needed) {
            t.note(format!("{name} holds the fact but was not retrieved, so the reply has nothing to ground it"));
        } else if !included.contains(&needed) {
            t.note(format!(
                "{name} was retrieved but did not fit the token budget, so the reply has nothing to ground it"
            ));
        } else {
            t.note(format!(
                "{name} was in the prompt, but the stand-in copied another sentence that matches the question at least as well"
            ));
        }
    } else {
        t.note("No chunk of the corpus holds the fact, so nothing retrieved could ground the reply");
    }
}
