//! The key-value cache: a model writes one token at a time, and every new token attends to all the
//! tokens before it through their keys and values. Without a cache each step computes the keys and
//! values of the whole prefix again; with it, each step computes one new row and reuses the rest.
//! A request that shares only the start of an earlier one keeps the rows up to the first difference.
//!
//! The "model" is one attention head with hand-set weights and a made-up vocabulary: the mechanism of
//! the cache is real, the text it writes means nothing.

use algoviz::prelude::*;

// The columns of both tables; the colour of a row's token cell is the row's state.
const TOKEN: usize = 0;
const K1: usize = 1;
const K2: usize = 2;
const V1: usize = 3;
const V2: usize = 4;
const COLUMNS: [&str; 5] = ["token", "k1", "k2", "v1", "v2"];

type Vector = Vec<i64>;
type Matrix = Vec<Vec<i64>>;

/// A matrix times a vector.
fn times(matrix: &Matrix, vector: &Vector) -> Vector {
    let mut out = Vec::new();
    for row in matrix {
        let mut total = 0;
        for c in 0..vector.len() {
            total += row[c] * vector[c];
        }
        out.push(total);
    }
    out
}

/// One attention head. A position's input is the sum of the embeddings up to it: a stand-in for
/// the layers below, in which every position has already taken in the tokens before it.
struct Model {
    tokens: Vec<String>,
    embedding: Matrix, // one vector per token
    query: Matrix,
    key: Matrix,
    value: Matrix,
    unembedding: Matrix, // one vector per token
}

impl Model {
    /// The input vector of a position: the one before it (empty at the start) plus this token's embedding.
    fn state(&self, before: &Vector, token: &str) -> Vector {
        let index = self.tokens.iter().position(|x| x == token).unwrap();
        let mut e = self.embedding[index].clone();
        for c in 0..before.len() {
            e[c] += before[c];
        }
        e
    }

    /// Attend from the last position over every key, mix the values and pick the best-scoring token.
    fn next_token(&self, state: &Vector, keys: &[Vector], values: &[Vector]) -> String {
        let q = times(&self.query, state);
        let mut scores = Vec::new();
        for k in keys {
            scores.push(q[0] * k[0] + q[1] * k[1]);
        }
        let mut largest = scores[0];
        for &score in &scores {
            if largest < score {
                largest = score;
            }
        }
        let mut weights = Vec::new();
        let mut total = 0.0;
        for &score in &scores {
            weights.push(fmath::exp((score - largest) as f64));
        }
        for &w in &weights {
            total += w;
        }
        let mut mixed0 = 0.0;
        let mut mixed1 = 0.0;
        for j in 0..values.len() {
            mixed0 += weights[j] / total * values[j][0] as f64;
            mixed1 += weights[j] / total * values[j][1] as f64;
        }
        let mut best = 0;
        let mut best_score = 0.0;
        for i in 0..self.tokens.len() {
            let score = self.unembedding[i][0] as f64 * mixed0 + self.unembedding[i][1] as f64 * mixed1;
            if i == 0 || score > best_score {
                best = i;
                best_score = score;
            }
        }
        self.tokens[best].clone()
    }
}

/// Counts the key-value rows one way of generating computes: per step on the chart, and in all.
struct Meter<'a> {
    name: String,
    chart: &'a TracedPlot,
    t: Tracer,
    steps: i64,
    total: i64,
}

impl<'a> Meter<'a> {
    fn new(name: &str, chart: &'a TracedPlot, t: &Tracer) -> Meter<'a> {
        Meter { name: name.to_string(), chart, t: t.clone(), steps: 0, total: 0 }
    }

    fn step(&mut self, rows: i64) {
        self.steps += 1;
        self.total += rows;
        self.chart.add(&self.name, self.steps, rows);
        self.t.set(format!("rows computed {}", self.name), self.total);
    }
}

/// Show a freshly computed key and value.
fn write(table: &mut TracedGrid, row: usize, key: &Vector, value: &Vector) {
    table.set(row, K1, key[0]);
    table.set(row, K2, key[1]);
    table.set(row, V1, value[0]);
    table.set(row, V2, value[1]);
}

/// Write `count` tokens after the prompt, running the model over the whole text again at every step.
/// `table` may be none: then the run is only counted, not drawn.
fn generate_uncached(
    model: &Model,
    prompt: &[String],
    count: i64,
    mut table: Option<&mut TracedGrid>,
    meter: &mut Meter,
) -> Vec<String> {
    let mut text = prompt.to_vec();
    let mut marked = 0; // rows already coloured as computed: here every row is computed again at every step
    if let Some(table) = table.as_deref_mut() {
        for token in &text {
            let row = table.add_labelled_row(&(table.rows() + 1).to_string());
            table.set_text(row, TOKEN, token);
        }
    }
    for _ in 0..count {
        let mut state = Vector::new();
        let mut keys: Vec<Vector> = Vec::new();
        let mut values: Vec<Vector> = Vec::new();
        for j in 0..text.len() {
            state = model.state(&state, &text[j]);
            keys.push(times(&model.key, &state));
            values.push(times(&model.value, &state));
            if let Some(table) = table.as_deref_mut() {
                write(table, j, &keys[keys.len() - 1], &values[values.len() - 1]);
                if j >= marked {
                    table.mark(j, TOKEN, "frontier");
                    marked = j + 1;
                }
            }
        }
        meter.step(text.len() as i64);
        let token = model.next_token(&state, &keys, &values);
        text.push(token.clone());
        if let Some(table) = table.as_deref_mut() {
            let row = table.add_labelled_row(&(table.rows() + 1).to_string());
            table.set_text(row, TOKEN, &token);
        }
    }
    text
}

/// The keys and values of the text so far, one row per token, kept between steps and between requests.
struct KvCache {
    table: TracedGrid,
    text: Vec<String>,   // the tokens the rows belong to
    states: Vec<Vector>, // each position's input vector: what the layers below would cache
    keys: Vec<Vector>,
    values: Vec<Vector>,
    fresh: Vec<usize>, // the rows computed in the latest step
    filled: usize,     // how many rows of the table show a key and a value
}

impl KvCache {
    fn new(table: TracedGrid) -> KvCache {
        KvCache {
            table,
            text: Vec::new(),
            states: Vec::new(),
            keys: Vec::new(),
            values: Vec::new(),
            fresh: Vec::new(),
            filled: 0,
        }
    }

    fn size(&self) -> usize {
        self.text.len()
    }

    /// The rows computed in the latest step are from now on rows that are reused.
    fn settle(&mut self) {
        for &row in &self.fresh {
            self.table.mark(row, TOKEN, "done");
        }
        self.fresh.clear();
    }

    /// Keep the rows of the longest prefix shared with the new prompt and throw the rest away: every
    /// later row was computed from a token that is no longer there. Returns the number of rows kept.
    fn keep_prefix(&mut self, prompt: &[String]) -> usize {
        let mut kept = 0;
        while kept < prompt.len() && kept < self.text.len() && prompt[kept] == self.text[kept] {
            kept += 1;
        }
        self.settle();
        for row in kept..self.table.rows() {
            let computed = row < self.filled;
            // A row with nothing computed that the prompt overwrites needs no mark.
            if computed || row >= prompt.len() {
                self.table.mark(row, TOKEN, "rejected");
            }
            if computed {
                for c in [K1, K2, V1, V2] {
                    self.table.clear(row, c);
                }
            }
        }
        self.filled = self.filled.min(kept);
        self.text.truncate(kept);
        self.states.truncate(kept);
        self.keys.truncate(kept);
        self.values.truncate(kept);
        kept
    }

    /// Put a token in the table, in a new row or in a row that was thrown away. Its key and value are not computed yet.
    fn show(&mut self, row: usize, token: &str) {
        if row == self.table.rows() {
            self.table.add_labelled_row(&(row + 1).to_string());
        } else {
            self.table.mark(row, TOKEN, "idle");
        }
        self.table.set_text(row, TOKEN, token);
    }

    /// Compute the key and value of one more token. Nothing already stored is touched.
    fn append(&mut self, model: &Model, token: &str) {
        let row = self.size();
        let empty = Vector::new();
        let state = model.state(if row > 0 { &self.states[row - 1] } else { &empty }, token);
        self.text.push(token.to_string());
        self.keys.push(times(&model.key, &state));
        self.values.push(times(&model.value, &state));
        self.states.push(state);
        write(&mut self.table, row, &self.keys[row], &self.values[row]);
        self.filled = row + 1;
        self.table.mark(row, TOKEN, "frontier");
        self.fresh.push(row);
    }
}

/// Write `count` tokens after the prompt, computing only the rows the cache does not hold.
fn generate_cached(
    model: &Model,
    prompt: &[String],
    count: i64,
    cache: &mut KvCache,
    meter: &mut Meter,
) -> Vec<String> {
    let kept = cache.keep_prefix(prompt);
    let mut text = prompt.to_vec();
    for (row, token) in text.iter().enumerate().skip(kept) {
        cache.show(row, token);
    }
    for _ in 0..count {
        cache.settle();
        let mut computed = 0;
        while cache.size() < text.len() {
            let token = text[cache.size()].clone();
            cache.append(model, &token);
            computed += 1;
        }
        meter.step(computed);
        let token = model.next_token(&cache.states[cache.size() - 1], &cache.keys, &cache.values);
        text.push(token.clone());
        cache.show(text.len() - 1, &token);
    }
    text
}

fn matrix_of(rows: &Json) -> Matrix {
    rows.as_array().iter().map(|row| row.as_i64_vec()).collect()
}

fn words_of(text: &str) -> Vec<String> {
    text.split_whitespace().map(|word| word.to_string()).collect()
}

fn joined(words: &[String], from: usize) -> String {
    words[from..].join(" ")
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Computed in this step");
    t.legend("done", "Reused from the cache");
    t.legend("rejected", "Thrown away");
    let model = Model {
        tokens: input["model"]["vocabulary"].as_string_vec(),
        embedding: matrix_of(&input["model"]["embedding"]),
        query: matrix_of(&input["model"]["query"]),
        key: matrix_of(&input["model"]["key"]),
        value: matrix_of(&input["model"]["value"]),
        unembedding: matrix_of(&input["model"]["unembedding"]),
    };
    let chart = t.plot("work per step", &["without cache", "with cache"], "step", "rows computed");
    let mut recomputed: Option<TracedGrid> = None; // none when the uncached run is not drawn
    if input["show_uncached"].as_bool() {
        recomputed = Some(t.table("recomputed", NO_LABELS, &COLUMNS));
    }
    let mut cache = KvCache::new(t.table("cache", NO_LABELS, &COLUMNS));
    let mut plain = Meter::new("without cache", &chart, t);
    let mut cached = Meter::new("with cache", &chart, t);
    let requests = input["requests"].as_array();
    for (r, request) in requests.iter().enumerate() {
        let prompt = words_of(request["prompt"].as_str());
        let count = request["generate"].as_i64();
        if requests.len() > 1 {
            t.set("request", r + 1);
        }
        // Only the first request's uncached run is drawn; later ones are run just to count their work.
        let plain_before = plain.total;
        let cached_before = cached.total;
        let drawn = if r == 0 { recomputed.as_mut() } else { None };
        let expected = generate_uncached(&model, &prompt, count, drawn, &mut plain);
        let text = generate_cached(&model, &prompt, count, &mut cache, &mut cached);
        let same = if text == expected { "the same text" } else { "a different text" };
        t.note(format!(
            "Request {}: \"{}\" after \"{}\". With the cache: {}, {} rows computed instead of {}",
            r + 1,
            joined(&text, prompt.len()),
            joined(&prompt, 0),
            same,
            cached.total - cached_before,
            plain.total - plain_before
        ));
    }
}
