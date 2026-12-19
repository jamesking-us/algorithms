//! Learned index: a model of "where in the sorted array is this key?" in place of a search tree.
//!
//! Fit a straight line of position against key by least squares and record the largest error it makes on
//! the stored keys. A lookup predicts a position and binary-searches only the window of that many slots
//! either side. The two-stage version uses the first line to choose one of a few second-stage lines, each
//! fitted to its own stretch of keys and each with its own, smaller, error bound.

use algoviz::prelude::*;

// Columns of the models table.
const KEYS: usize = 0;
const ERROR: usize = 1;

/// position = slope * key + intercept, fitted to `count` keys, and wrong by at most `error` slots on them.
#[derive(Clone, Copy, Default)]
struct Line {
    slope: f64,
    intercept: f64,
    count: i64,
    error: i64,
}

/// The slot the line predicts for a key, rounded and kept inside an array of `size` slots.
fn predict(line: &Line, key: i64, size: i64) -> i64 {
    let p = line.slope * key as f64 + line.intercept;
    if p <= 0.0 {
        return 0;
    }
    if p >= (size - 1) as f64 {
        return size - 1;
    }
    (p + 0.5) as i64
}

/// The least-squares line through the points (keys[i], i) for the `count` slots from `first` on.
fn fit(keys: &[i64], first: i64, count: i64, size: i64) -> Line {
    if count == 0 {
        return Line::default();
    }
    let mut mean_key = 0.0;
    let mut mean_slot = 0.0;
    for i in first..first + count {
        mean_key += keys[i as usize] as f64;
        mean_slot += i as f64;
    }
    mean_key /= count as f64;
    mean_slot /= count as f64;
    let mut spread = 0.0; // the sum of (key - mean)^2
    let mut together = 0.0; // the sum of (key - mean) * (slot - mean)
    for i in first..first + count {
        let key = keys[i as usize] as f64;
        spread += (key - mean_key) * (key - mean_key);
        together += (key - mean_key) * (i as f64 - mean_slot);
    }
    let slope = if spread > 0.0 { together / spread } else { 0.0 };
    let mut line = Line { slope, intercept: mean_slot - slope * mean_key, count, error: 0 };
    for i in first..first + count {
        let guess = predict(&line, keys[i as usize], size);
        let miss = if i > guess { i - guess } else { guess - i };
        if miss > line.error {
            line.error = miss;
        }
    }
    line
}

fn padded(keys: &[i64], capacity: usize) -> Vec<i64> {
    let mut slots = keys.to_vec();
    slots.resize(capacity, 0);
    slots
}

fn model_names(stages: i64, leaves: i64) -> Vec<String> {
    if stages != 2 {
        return vec!["line".to_string()];
    }
    let mut rows = vec!["one line".to_string()];
    for leaf in 0..leaves {
        rows.push(format!("leaf {leaf}"));
    }
    rows
}

/// The line between two keys, moved up by `shift` slots, for drawing.
fn segment(line: &Line, low: i64, high: i64, shift: i64) -> Vec<(f64, f64)> {
    vec![
        (low as f64, line.slope * low as f64 + line.intercept + shift as f64),
        (high as f64, line.slope * high as f64 + line.intercept + shift as f64),
    ]
}

struct LearnedIndex {
    t: Tracer,
    plane: TracedPlane,
    stages: i64,
    leaves: i64,
    size: i64,
    keys: TracedArray,
    models: TracedGrid,
    points: Vec<usize>,
    root: Line,
    leaf_lines: Vec<Line>,
    trained_size: i64,
    stale: i64,       // inserts since the models were fitted
    slack: i64,       // how many of those the error bounds have been widened for
    probes: [i64; 3], // by binary search, by the one line, by the two stages
    marked: Vec<i64>, // slots marked as found or missed
}

impl LearnedIndex {
    fn new(
        keys: &[i64],
        capacity: usize,
        stages: i64,
        leaves: i64,
        mut plane: TracedPlane,
        t: &Tracer,
    ) -> LearnedIndex {
        let array = t.array("keys", padded(keys, capacity));
        // The table of models, made after the array has been given its extent.
        if capacity > keys.len() {
            array.extent(keys.len(), capacity);
        }
        let models = t.table("models", &model_names(stages, leaves), &["keys", "max error"]);
        let mut points = Vec::new();
        for (i, &key) in keys.iter().enumerate() {
            points.push(plane.add(key, i));
        }
        let mut index = LearnedIndex {
            t: t.clone(),
            plane,
            stages,
            leaves,
            size: keys.len() as i64,
            keys: array,
            models,
            points,
            root: Line::default(),
            leaf_lines: Vec::new(),
            trained_size: 0,
            stale: 0,
            slack: 0,
            probes: [0, 0, 0],
            marked: Vec::new(),
        };
        index.train();
        index
    }

    fn stale(&self) -> i64 {
        self.stale
    }

    /// Fit the line to the keys as they are now and, with two stages, a line for each leaf.
    fn train(&mut self) {
        let keys = self.stored();
        self.trained_size = self.size;
        self.stale = 0;
        self.slack = 0;
        self.root = fit(&keys, 0, self.size, self.size);
        self.show_root();
        self.leaf_lines.clear();
        if self.stages == 2 {
            // The first line is never steeper downhill than flat, so the keys of one leaf are next to each other.
            let mut start = 0;
            for leaf in 0..self.leaves {
                let mut end = start;
                while end < self.size && self.leaf_of(keys[end as usize]) == leaf {
                    end += 1;
                }
                let line = fit(&keys, start, end - start, self.size);
                self.leaf_lines.push(line);
                self.models.set(1 + leaf, KEYS, line.count);
                self.models.set(1 + leaf, ERROR, line.error);
                for i in start..end {
                    self.plane.group(self.points[i as usize], leaf);
                }
                let name = format!("leaf {leaf}");
                if end > start {
                    self.plane.path(
                        &name,
                        &segment(&line, keys[start as usize], keys[(end - 1) as usize], 0),
                        false,
                        "path",
                    );
                } else {
                    self.plane.path(&name, &[], false, None);
                }
                start = end;
            }
        }
    }

    /// Look the key up by binary search, by the one line and, with two stages, by a leaf's line.
    /// Returns the slot each of them found, -1 for none.
    fn lookup(&mut self, key: i64) -> Vec<i64> {
        self.t.set("looking for", key);
        let mut result = self.search("binary search", key, 0, self.size - 1);
        let mut answers = vec![result.0];
        self.probes[0] += result.1;
        self.t.set("probes: binary search", self.probes[0]);
        let root = self.root;
        result = self.window("one line", key, &root, root.error + self.slack);
        answers.push(result.0);
        self.probes[1] += result.1;
        self.t.set("probes: one line", self.probes[1]);
        if self.stages == 2 {
            let line = self.leaf_lines[self.leaf_of(key) as usize];
            if line.count == 0 {
                result = (-1, 0); // no stored key is sent to this leaf, so this one is not stored
            } else {
                result = self.window("two stages", key, &line, line.error);
            }
            answers.push(result.0);
            self.probes[2] += result.1;
            self.t.set("probes: two stages", self.probes[2]);
        }
        let last = *answers.last().unwrap();
        if last >= 0 {
            self.keys.mark(last, "done");
            self.marked.push(last);
        } else if answers[0] >= 0 {
            self.keys.mark(answers[0], "target");
            self.marked.push(answers[0]);
            self.t.note(format!(
                "{} is stored in slot {}, but the model looked only where its old error bound allowed: the key is missed",
                key, answers[0]
            ));
        }
        answers
    }

    /// Put a new key in its sorted place. Every later key moves up one slot, and the models know nothing of it.
    fn insert(&mut self, key: i64) {
        for &i in &self.marked {
            self.keys.mark(i, "idle"); // the marks would stay behind while the keys move on
        }
        self.marked.clear();
        let mut at: i64 = 0;
        while at < self.size && self.keys.peek(at) < key {
            at += 1;
        }
        let mut i = self.size;
        while i > at {
            let value = self.keys.peek(i - 1);
            self.keys.set(i, value);
            i -= 1;
        }
        self.keys.set(at, key);
        self.size += 1;
        for i in at as usize..self.points.len() {
            let point = self.points[i];
            let x = self.plane.x(point);
            self.plane.move_to(point, x, i + 1);
        }
        let added = self.plane.add(key, at);
        self.points.insert(at as usize, added);
        self.stale += 1;
        if self.stages == 2 {
            self.t.note(
                "A leaf's bound says nothing about a new key at its edge, so the two-stage model is fitted again",
            );
            self.train();
        }
    }

    /// Allow for the inserts since training: each moved a stored key by at most one slot.
    fn widen(&mut self) {
        self.slack = self.stale;
        self.show_root();
    }

    fn stored(&self) -> Vec<i64> {
        let mut keys = Vec::new();
        for i in 0..self.size {
            keys.push(self.keys.peek(i));
        }
        keys
    }

    fn show_root(&mut self) {
        let keys = self.stored();
        let bound = self.root.error + self.slack;
        self.models.set(0, KEYS, self.root.count);
        self.models.set(0, ERROR, bound);
        let front = keys[0];
        let back = *keys.last().unwrap();
        self.plane.path("line", &segment(&self.root, front, back, 0), false, "active");
        self.plane.path("upper bound", &segment(&self.root, front, back, bound), false, "frontier");
        self.plane.path("lower bound", &segment(&self.root, front, back, -bound), false, "frontier");
    }

    /// The second-stage line the first line sends a key to.
    fn leaf_of(&self, key: i64) -> i64 {
        predict(&self.root, key, self.trained_size) * self.leaves / self.trained_size
    }

    /// Binary search for the key in slots lo..hi. Returns its slot, or -1, and the number of keys looked at.
    fn search(&self, name: &str, key: i64, mut lo: i64, mut hi: i64) -> (i64, i64) {
        let mut probes = 0;
        let mut found = -1;
        self.keys.range(name, lo, hi);
        while lo <= hi && found < 0 {
            let mid = (lo + hi) / 2;
            probes += 1;
            let value = self.keys.get(mid);
            if value == key {
                found = mid;
            } else if value < key {
                lo = mid + 1;
                self.keys.range(name, lo, hi);
            } else {
                hi = mid - 1;
                self.keys.range(name, lo, hi);
            }
        }
        self.keys.range(name, 0, -1);
        (found, probes)
    }

    /// Predict a slot for the key and search only within `bound` slots of it.
    fn window(&self, name: &str, key: i64, line: &Line, bound: i64) -> (i64, i64) {
        let guess = predict(line, key, self.size);
        self.keys.pointer("predicted", guess);
        let lo = if guess - bound > 0 { guess - bound } else { 0 };
        let hi = if guess + bound < self.size - 1 { guess + bound } else { self.size - 1 };
        let result = self.search(name, key, lo, hi);
        self.keys.pointer("predicted", -1);
        result
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "Fitted line");
    t.legend("frontier", "Error bound");
    t.legend("path", "Second-stage line");
    t.legend("done", "Found");
    t.legend("target", "Stored, but missed");
    let operations = input["operations"].as_array();
    let mut inserts = 0;
    for operation in operations {
        if operation[0].as_str() == "insert" {
            inserts += 1;
        }
    }
    let plane = t.plane("positions", &input["plane"]);
    let keys = input["keys"].as_i64_vec();
    let mut index =
        LearnedIndex::new(&keys, keys.len() + inserts, input["stages"].as_i64(), input["leaves"].as_i64(), plane, t);
    for operation in operations {
        let kind = operation[0].as_str();
        if kind == "lookup" {
            index.lookup(operation[1].as_i64());
        } else if kind == "insert" {
            let key = operation[1].as_i64();
            t.note(format!("Insert {key}: the keys after it each move up one slot"));
            index.insert(key);
        } else if kind == "widen" {
            t.note(format!(
                "Widen the error bound by {}, the number of inserts since the line was fitted",
                index.stale()
            ));
            index.widen();
        } else if kind == "retrain" {
            t.note("Fit the model again to the keys as they are now");
            index.train();
        }
    }
}
