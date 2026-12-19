//! Agent memory: a store of short records, each with the time it was last used, an importance from 1 to
//! 10 and a few keywords. A query scores every record on recency (which decays exponentially with the time
//! since the record was last used), importance and relevance, recalls the k best, and marks them as used
//! now. When the store is full, the record that scores lowest is evicted. Relevance is the share of the
//! query's keywords a record has: a stand-in for the similarity of two embeddings.

use algoviz::prelude::*;

const LAST_USED: usize = 0; // the columns of the table
const RECENCY: usize = 1;
const IMPORTANCE: usize = 2;
const RELEVANCE: usize = 3;
const TOTAL: usize = 4;

/// 100 for a record used just now, falling by a factor of e every `decay` time units.
fn recency(age: i64, decay: i64) -> i64 {
    (100.0 * fmath::exp(-(age as f64) / decay as f64) + 0.5) as i64
}

/// A stand-in for embedding similarity: the percentage of the query's keywords the record has.
fn keyword_overlap(query: &[String], keywords: &[String]) -> i64 {
    if query.is_empty() {
        return 0;
    }
    let mut shared = 0;
    for word in query {
        if keywords.contains(word) {
            shared += 1;
        }
    }
    100 * shared / query.len() as i64
}

struct MemoryStore {
    table: TracedGrid,
    t: Tracer,
    weights: Vec<i64>, // of recency, importance and relevance
    decay: i64,
    capacity: usize,
    texts: Vec<String>,
    last_used: Vec<i64>,
    importance: Vec<i64>,
    keywords: Vec<Vec<String>>,
    live: Vec<bool>,      // false once a record has been evicted
    count: usize,         // live records
    recalled: Vec<usize>, // the records the last query recalled
}

impl MemoryStore {
    fn new(table: TracedGrid, t: &Tracer, weights: Vec<i64>, decay: i64, capacity: usize) -> MemoryStore {
        MemoryStore {
            table,
            t: t.clone(),
            weights,
            decay,
            capacity,
            texts: Vec::new(),
            last_used: Vec::new(),
            importance: Vec::new(),
            keywords: Vec::new(),
            live: Vec::new(),
            count: 0,
            recalled: Vec::new(),
        }
    }

    /// Add a record, first evicting the lowest-scoring one if the store is full. Return the number of
    /// the evicted record, if any.
    fn store(&mut self, now: i64, text: &str, importance: i64, keywords: Vec<String>) -> Option<usize> {
        self.clear_marks();
        let mut evicted: Option<usize> = None;
        if self.count == self.capacity {
            let mut lowest = 0;
            for record in 0..self.texts.len() {
                if !self.live[record] {
                    continue;
                }
                let total = self.score(record, now, &[]); // nothing is being asked: relevance counts for nothing
                if evicted.is_none() || total < lowest {
                    evicted = Some(record);
                    lowest = total;
                }
            }
            let out = evicted.expect("a full store holds a record");
            self.live[out] = false;
            self.count -= 1;
            for column in 0..=TOTAL {
                self.table.mark(out, column, "rejected");
            }
            self.t.note(format!(
                "The store is full: \"{}\" has the lowest score ({lowest}) and is evicted",
                self.texts[out]
            ));
        }
        let row = self.table.add_labelled_row(text);
        self.texts.push(text.to_string());
        self.last_used.push(now);
        self.importance.push(importance);
        self.keywords.push(keywords);
        self.live.push(true);
        self.count += 1;
        self.table.set(row, LAST_USED, now);
        self.table.set(row, IMPORTANCE, 10 * importance);
        evicted
    }

    /// Score every record, return the k best (highest total first, the older record on a tie), and mark
    /// them as used now.
    fn recall(&mut self, now: i64, query: &[String], k: usize) -> Vec<usize> {
        self.clear_marks();
        let records = self.texts.len();
        let mut totals = vec![0; records];
        for record in 0..records {
            if self.live[record] {
                totals[record] = self.score(record, now, query);
            }
        }
        let mut chosen: Vec<usize> = Vec::new();
        while chosen.len() < k && chosen.len() < self.count {
            let mut best: Option<usize> = None;
            for record in 0..records {
                let taken = chosen.contains(&record);
                if self.live[record] && !taken && best.is_none_or(|b| totals[record] > totals[b]) {
                    best = Some(record);
                }
            }
            let best = best.expect("a live record is left");
            chosen.push(best);
            self.table.mark(best, TOTAL, "done");
        }
        for &record in &chosen {
            // recalling a memory refreshes it
            self.last_used[record] = now;
            self.table.set(record, LAST_USED, now);
        }
        self.recalled = chosen.clone();
        chosen
    }

    /// Fill in the three components of a record's score for this moment and query; return the total.
    fn score(&mut self, record: usize, now: i64, query: &[String]) -> i64 {
        let recent = recency(now - self.last_used[record], self.decay);
        let relevant = keyword_overlap(query, &self.keywords[record]);
        let total =
            self.weights[0] * recent + self.weights[1] * 10 * self.importance[record] + self.weights[2] * relevant;
        self.table.set(record, RECENCY, recent);
        self.table.set(record, RELEVANCE, relevant);
        self.table.set(record, TOTAL, total);
        total
    }

    fn clear_marks(&mut self) {
        for &record in &self.recalled {
            if self.live[record] {
                self.table.mark(record, TOTAL, "idle");
            }
        }
        self.recalled.clear();
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Recalled");
    t.legend("rejected", "Evicted");
    let table = t.table("memory", NO_LABELS, &["last used", "recency", "importance", "relevance", "total"]);
    let weights = input["weights"].as_i64_vec();
    let mut store = MemoryStore::new(table, t, weights.clone(), input["decay"].as_i64(), input["capacity"].as_usize());
    let k = input["k"].as_usize();
    t.set("weights", format!("recency x{}, importance x{}, relevance x{}", weights[0], weights[1], weights[2]));
    for event in input["events"].as_array() {
        let now = event["time"].as_i64();
        let keywords = event["keywords"].as_string_vec();
        t.set("time", now);
        if event["kind"].as_str() == "store" {
            store.store(now, event["text"].as_str(), event["importance"].as_i64(), keywords);
            continue;
        }
        t.set("query", keywords.join(" "));
        let recalled = store.recall(now, &keywords, k);
        let names: Vec<String> = recalled.iter().map(|&record| format!("\"{}\"", store.texts[record])).collect();
        t.note(format!(
            "Query \"{}\" at time {now} recalls: {}",
            event["text"].as_str(),
            if recalled.is_empty() { "nothing".to_string() } else { names.join(", ") }
        ));
    }
}
