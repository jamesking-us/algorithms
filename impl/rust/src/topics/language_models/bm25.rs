//! BM25: rank documents for a keyword query. A query word counts for more the rarer it is in the
//! collection and the more often it occurs in the document, with less gain from each repeat, and
//! occurrences in a long document count for less. A token here is a whitespace-separated word.

use algoviz::prelude::*;

/// The number to two decimal places without trailing zeros, written the same way in every language.
fn decimal(value: f64) -> String {
    let hundredths = (value.abs() * 100.0 + 0.5).floor() as i64;
    let mut text = (hundredths / 100).to_string();
    if hundredths % 100 != 0 {
        text += &format!(".{}", hundredths % 100 / 10);
        if hundredths % 10 != 0 {
            text += &(hundredths % 10).to_string();
        }
    }
    if value < 0.0 && hundredths > 0 { format!("-{text}") } else { text }
}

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

/// The different words of a list, in order of first appearance.
fn distinct(words: &[String]) -> Vec<String> {
    let mut found: Vec<String> = Vec::new();
    for word in words {
        if !found.contains(word) {
            found.push(word.clone());
        }
    }
    found
}

/// How much one occurrence of a word is worth: large for a word few documents contain, near zero for one in all.
fn inverse_document_frequency(documents: i64, containing: i64) -> f64 {
    fmath::log(1.0 + ((documents - containing) as f64 + 0.5) / (containing as f64 + 0.5))
}

/// One query word's part of one document's score.
fn term_score(idf: f64, frequency: i64, length: i64, average_length: f64, k1: f64, b: f64) -> f64 {
    if frequency == 0 {
        return 0.0;
    }
    let crowding = 1.0 - b + b * length as f64 / average_length; // 1 for a document of average length
    idf * frequency as f64 * (k1 + 1.0) / (frequency as f64 + k1 * crowding)
}

fn count_rows(documents: &[String]) -> Vec<String> {
    let mut rows = Vec::new();
    for (d, document) in documents.iter().enumerate() {
        rows.push(format!("D{}: {}", d + 1, document));
    }
    rows.push("documents with the word".to_string());
    rows.push("idf".to_string());
    rows
}

fn score_rows(documents: usize) -> Vec<String> {
    (0..documents).map(|d| format!("D{}", d + 1)).collect()
}

fn with(mut columns: Vec<String>, more: &[&str]) -> Vec<String> {
    for &column in more {
        columns.push(column.to_string());
    }
    columns
}

/// A small collection ready to be searched: for each document its length and how often each
/// query word occurs in it, in the table `counts`, and the scores as they are worked out.
struct Bm25 {
    t: Tracer,
    documents: Vec<String>,
    words: Vec<String>,
    k1: f64,
    b: f64,
    counts: TracedGrid,
    scores: TracedGrid,
    average_length: f64,
    idf: Vec<f64>,
}

impl Bm25 {
    fn new(t: &Tracer, documents: &[String], words: &[String], k1: f64, b: f64) -> Bm25 {
        Bm25 {
            t: t.clone(),
            documents: documents.to_vec(),
            words: words.to_vec(),
            k1,
            b,
            counts: t.table("counts", &count_rows(documents), &with(words.to_vec(), &["length"])),
            scores: t.table("scores", &score_rows(documents.len()), &with(words.to_vec(), &["score", "rank"])),
            average_length: 1.0,
            idf: Vec::new(),
        }
    }

    /// Count the document's tokens and how often each query word occurs among them.
    fn count_document(&mut self, d: usize) {
        let tokens = split_words(&self.documents[d]);
        let words = self.words.len();
        for j in 0..words {
            let mut frequency = 0;
            for token in &tokens {
                if *token == self.words[j] {
                    frequency += 1;
                }
            }
            self.counts.set(d, j, frequency);
        }
        self.counts.set(d, words, tokens.len());
    }

    /// Work out the average document length and each query word's inverse document frequency.
    fn weigh_words(&mut self) {
        let documents = self.documents.len();
        let words = self.words.len();
        let mut total = 0;
        for d in 0..documents {
            total += self.counts.value(d, words);
        }
        if total > 0 {
            self.average_length = total as f64 / documents as f64;
        }
        self.t.set("average length", decimal(self.average_length));
        for j in 0..words {
            let mut containing = 0;
            for d in 0..documents {
                if self.counts.get(d, j) > 0 {
                    containing += 1;
                }
            }
            self.counts.set(documents, j, containing);
            self.idf.push(inverse_document_frequency(documents as i64, containing));
            self.counts.set_real(documents + 1, j, self.idf[j]);
        }
    }

    /// The document's BM25 score: the sum of every query word's part.
    fn score(&mut self, d: usize) -> f64 {
        let words = self.words.len();
        let length = self.counts.get(d, words);
        let mut total = 0.0;
        for j in 0..words {
            let frequency = self.counts.get(d, j);
            let part = term_score(self.idf[j], frequency, length, self.average_length, self.k1, self.b);
            self.scores.set_real(d, j, part);
            total += part;
        }
        self.scores.set_real(d, words, total);
        total
    }
}

/// The documents from highest score to lowest. Equal scores keep their original order.
fn ranking(scores: &[f64]) -> Vec<usize> {
    let mut order: Vec<usize> = Vec::new();
    for d in 0..scores.len() {
        let mut place = order.len();
        while place > 0 && scores[d] > scores[order[place - 1]] {
            place -= 1;
        }
        order.insert(place, d);
    }
    order
}

pub fn run(input: &Json, t: &Tracer) {
    let documents = input["documents"].as_string_vec();
    let words = distinct(&split_words(input["query"].as_str()));
    let columns = words.len();
    t.legend("path", "Best match");
    t.set("query", input["query"].as_str());
    t.set("k1", decimal(input["k1"].as_f64()));
    t.set("b", decimal(input["b"].as_f64()));
    let mut index = Bm25::new(t, &documents, &words, input["k1"].as_f64(), input["b"].as_f64());
    for d in 0..documents.len() {
        index.count_document(d);
    }
    index.weigh_words();
    let mut scores = Vec::new();
    for d in 0..documents.len() {
        scores.push(index.score(d));
    }
    let order = ranking(&scores);
    for (rank, &d) in order.iter().enumerate() {
        index.scores.set(d, columns + 1, rank + 1);
    }
    if !order.is_empty() {
        index.scores.mark(order[0], columns, "path");
        index.scores.mark(order[0], columns + 1, "path");
        t.set("best", format!("D{}", order[0] + 1));
    }
}
