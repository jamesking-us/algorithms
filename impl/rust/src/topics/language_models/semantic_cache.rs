//! Semantic cache: keep the answers to earlier questions, and answer a new question from the cache when
//! it is close enough in meaning to a stored one. Closeness is the cosine similarity of the two questions'
//! embedding vectors, compared with a threshold; an entry can also expire after a time to live. Here an
//! embedding is a plain count of the question's words, and the model is a lookup table: each scripted
//! request carries the answer a call would return at that moment. The cache logic is the real mechanism.

use algoviz::prelude::*;

/// The words of a text, separated by spaces.
fn split_words(text: &str) -> Vec<String> {
    let mut words = Vec::new();
    let mut word = String::new();
    for ch in text.chars() {
        if ch == ' ' {
            if !word.is_empty() {
                words.push(word.clone());
            }
            word.clear();
        } else {
            word.push(ch);
        }
    }
    if !word.is_empty() {
        words.push(word);
    }
    words
}

/// A bag-of-words embedding: one dimension per word ever seen, holding how often the word occurs in the
/// question. A stand-in for a model's embedding, which would also place different words with the same
/// meaning close together.
fn embed(question: &str, vocabulary: &mut Vec<String>) -> Vec<i64> {
    let mut vector = vec![0; vocabulary.len()];
    for word in split_words(question) {
        let mut at = 0;
        while at < vocabulary.len() && vocabulary[at] != word {
            at += 1;
        }
        if at == vocabulary.len() {
            vocabulary.push(word);
            vector.push(0);
        }
        vector[at] += 1;
    }
    vector
}

/// The dot product. A vector made when fewer words were known is shorter: its missing entries are 0.
fn dot(a: &[i64], b: &[i64]) -> i64 {
    let mut total = 0;
    for k in 0..a.len().min(b.len()) {
        total += a[k] * b[k];
    }
    total
}

/// The cosine of the angle between two count vectors as a whole percentage, rounded down: the largest p
/// with (p / 100)^2 * |a|^2 * |b|^2 <= (a . b)^2. Whole numbers only, so no rounding differences.
fn similarity(a: &[i64], b: &[i64]) -> i64 {
    let product = dot(a, b);
    let lengths = dot(a, a) * dot(b, b);
    if lengths == 0 {
        return 0;
    }
    let mut percent = 0;
    while percent < 100 && (percent + 1) * (percent + 1) * lengths <= 10000 * product * product {
        percent += 1;
    }
    percent
}

/// Is the question at a smaller angle to vector a than to vector b? Compares the two squared cosines by
/// cross-multiplying, so that nothing is rounded. The question's own length is on both sides. Both
/// vectors share a word with the question, so neither is empty.
fn closer(question: &[i64], a: &[i64], b: &[i64]) -> bool {
    let dot_a = dot(question, a);
    let dot_b = dot(question, b);
    dot_a * dot_a * dot(b, b) > dot_b * dot_b * dot(a, a)
}

/// Stored questions with their vectors and answers. Entry k was stored by request k + 1 and has column
/// k of the table.
struct SemanticCache {
    threshold: i64,
    ttl: i64,
    columns: Vec<usize>, // the table column of each entry
    vectors: Vec<Vec<i64>>,
    answers: Vec<String>,
    expires: Vec<Option<i64>>, // an entry with no time to live does not expire
}

impl SemanticCache {
    fn new(threshold: i64, ttl: i64) -> SemanticCache {
        SemanticCache { threshold, ttl, columns: vec![], vectors: vec![], answers: vec![], expires: vec![] }
    }

    /// Compare the question with every live entry. Return the entry that is most similar, if its
    /// similarity reaches the threshold, else none. Of two equally similar the older wins.
    fn lookup(&self, table: &mut TracedGrid, row: usize, vector: &[i64], now: i64) -> Option<usize> {
        let mut best: Option<usize> = None;
        for k in 0..self.vectors.len() {
            if self.expires[k].is_some_and(|e| e <= now) {
                table.set_text(row, self.columns[k], "old");
                table.mark(row, self.columns[k], "frontier");
                continue;
            }
            table.set(row, self.columns[k], similarity(vector, &self.vectors[k]));
            if dot(vector, &self.vectors[k]) == 0 {
                continue; // no word in common: never a match, whatever the threshold
            }
            if best.is_none_or(|b| closer(vector, &self.vectors[k], &self.vectors[b])) {
                best = Some(k);
            }
        }
        best.filter(|&b| similarity(vector, &self.vectors[b]) >= self.threshold)
    }

    fn store(&mut self, column: usize, vector: Vec<i64>, answer: &str, now: i64) {
        self.columns.push(column);
        self.vectors.push(vector);
        self.answers.push(answer.to_string());
        self.expires.push(if self.ttl > 0 { Some(now + self.ttl) } else { None });
    }
}

struct Served {
    calls: i64, // requests that reached the model
    saved: i64, // requests answered from the cache
    wrong: i64, // of those, the ones served a wrong answer
}

/// Answer every request, from the cache where it allows.
fn serve(requests: &Json, threshold: i64, ttl: i64, table: &mut TracedGrid, t: &Tracer) -> Served {
    let mut cache = SemanticCache::new(threshold, ttl);
    let mut vocabulary = Vec::new();
    let served = requests.len(); // the column that says where each answer came from
    let mut calls = 0;
    let mut saved = 0;
    let mut wrong = 0;
    for i in 0..served {
        let question = requests[i]["question"].as_str();
        let fresh = requests[i]["answer"].as_str(); // what the model stand-in says if it is called now
        let now = requests[i]["at"].as_i64();
        t.set("minute", now);
        let vector = embed(question, &mut vocabulary);
        let Some(hit) = cache.lookup(table, i, &vector, now) else {
            calls += 1;
            cache.store(i, vector, fresh, now);
            table.set_text(i, served, "call");
            table.mark(i, served, "active");
            t.set("model calls", calls);
            continue;
        };
        saved += 1;
        let column = cache.columns[hit];
        table.set_text(i, served, &format!("#{}", column + 1));
        t.set("calls saved", saved);
        if cache.answers[hit] == fresh {
            table.mark(i, column, "done");
            table.mark(i, served, "done");
            if saved == 1 {
                t.note(format!(
                    "\"{question}\" is {}% similar to stored question {}, at or above the threshold of \
                     {threshold}%: its answer is served and the model is not called",
                    similarity(&vector, &cache.vectors[hit]),
                    column + 1
                ));
            }
        } else {
            wrong += 1;
            table.mark(i, column, "target");
            table.mark(i, served, "target");
            t.set("wrong answers served", wrong);
            t.note(format!(
                "\"{question}\" is served the answer stored for question {}, \"{}\". A call would have said \"{fresh}\"",
                column + 1,
                cache.answers[hit]
            ));
        }
    }
    Served { calls, saved, wrong }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "Model called, answer stored");
    t.legend("done", "Served from the cache");
    t.legend("target", "Wrong answer served from the cache");
    t.legend("frontier", "Expired entry");
    let requests = &input["requests"];
    let threshold = input["threshold"].as_i64();
    let ttl = input["ttl"].as_i64();
    let count = requests.len();
    let mut rows = Vec::new();
    let mut cols = Vec::new();
    for i in 0..count {
        rows.push(format!("{} {}", i + 1, requests[i]["question"].as_str()));
        cols.push((i + 1).to_string());
    }
    cols.push("answer from".to_string());
    let mut table = t.table("similarity", &rows, &cols);
    t.note(
        "Row i is request i. Column j holds its similarity, in percent, to the question stored by request j, \
         if that request reached the model and its answer was stored",
    );
    t.set("threshold (%)", threshold);
    if ttl > 0 {
        t.set("time to live (minutes)", ttl);
    }
    t.set("model calls", 0);
    t.set("calls saved", 0);
    t.set("wrong answers served", 0);
    let s = serve(requests, threshold, ttl, &mut table, t);
    if s.saved == 0 {
        t.note(format!(
            "Nothing reaches {threshold}%: all {} requests go to the model and the cache saves nothing",
            s.calls
        ));
    } else {
        t.note(format!(
            "{} of {count} requests reached the model and {} were answered from the cache, {} of them wrongly",
            s.calls, s.saved, s.wrong
        ));
    }
}
