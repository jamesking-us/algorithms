//! Streaming quantiles with a KLL-style sketch: compactors of k items stacked in levels. Level h
//! holds items that each stand for 2^h items of the stream. When a level is full it is sorted, every
//! other item is kept, from a random first position, and the kept items move up a level with double
//! the weight. The median or the 99th percentile is then read off the weighted items in order.
//!
//! Every compaction at level h moves any rank by at most 2^h, so the sum of those weights is a
//! bound on the rank error that holds for every stream; the random offsets make most errors cancel.

use algoviz::prelude::*;

/// Levels of at most k items; an item at level h weighs 2^h. k is even.
struct Sketch {
    k: usize,
    plane: TracedPlane,
    prng: Prng,
    random_offsets: bool,
    t: Tracer,
    levels: Vec<Vec<(i64, usize)>>, // each item: (value, point on the plane)
    bound: i64,                     // the most any rank can be off by: the weight of every compaction so far
}

impl Sketch {
    fn size(&self) -> usize {
        self.levels.iter().map(|level| level.len()).sum()
    }

    fn insert(&mut self, value: i64) {
        let point = self.plane.add(value, 0.0);
        self.levels[0].push((value, point));
        let mut h = 0;
        while self.levels[h].len() >= self.k {
            self.compact(h);
            h += 1;
        }
    }

    /// Sort a full level, keep every other item from a random start and move those up a level.
    fn compact(&mut self, h: usize) {
        let mut items = self.levels[h].clone();
        items.sort(); // by value, ties by point: the same order in every language
        let offset: usize = if self.random_offsets { self.prng.next_int(2) } else { 0 };
        let kept: Vec<(i64, usize)> = items.iter().skip(offset).step_by(2).copied().collect();
        let dropped: Vec<usize> = items.iter().skip(1 - offset).step_by(2).map(|item| item.1).collect();
        self.t.set("compaction", format!("level {h}: keep positions {offset}, {}, {}, ...", offset + 2, offset + 4));
        self.plane.mark_all(&dropped, "rejected");
        self.plane.remove_all(&dropped);
        if h + 1 == self.levels.len() {
            self.levels.push(Vec::new());
        }
        for &(value, point) in &kept {
            self.plane.move_to(point, value, h as f64 + 1.0);
        }
        self.levels[h].clear();
        self.levels[h + 1].extend(kept);
        self.bound += 1 << h;
        self.t.set("rank error bound", self.bound);
    }

    /// Every stored item as (value, weight, point), in order of value; ties by level, then point.
    fn weighted(&self) -> Vec<(i64, i64, usize)> {
        let mut items = Vec::new();
        for (h, level) in self.levels.iter().enumerate() {
            for &(value, point) in level {
                items.push((value, h, point));
            }
        }
        items.sort();
        items.into_iter().map(|(value, h, point)| (value, 1i64 << h, point)).collect()
    }

    /// The estimated number of stream items at or below the value.
    fn rank(&self, value: i64) -> i64 {
        self.weighted().iter().filter(|item| item.0 <= value).map(|item| item.1).sum()
    }

    /// The first stored item whose weighted rank reaches percent% of n, and its point.
    fn quantile(&self, percent: i64, n: i64) -> (i64, usize) {
        let mut total = 0;
        for (value, weight, point) in self.weighted() {
            total += weight;
            if total * 100 >= percent * n {
                return (value, point);
            }
        }
        panic!("the weights add up to less than n");
    }
}

/// The highest level n items can reach: level h appears once k items of weight 2^(h-1) have been seen.
fn top_level(k: i64, n: i64) -> i64 {
    let mut h = 0;
    while k * (1 << h) <= n {
        h += 1;
    }
    h
}

pub fn run(input: &Json, t: &Tracer) {
    let k = input["k"].as_i64();
    let stream = input["stream"].as_i64_vec();
    let n = stream.len() as i64;
    t.legend("rejected", "Discarded");
    t.legend("path", "Sketch answer");
    t.legend("target", "Exact answer");
    let levels = top_level(k, n);
    let top = levels as f64 + 0.5;
    let plane = t.plane(
        "sketch",
        &Json::object(vec![
            ("x_min", Json::from(0)),
            ("x_max", Json::from(1000)),
            ("y_min", Json::from(-0.5)),
            ("y_max", Json::from(top)),
            ("x_label", Json::from("value")),
            ("y_label", Json::from("level")),
        ]),
    );
    let memory = t.plot_with(
        "memory",
        &["stream", "sketch"],
        "items seen",
        "items stored",
        &PlotOptions { steps: &["sketch"], ..Default::default() },
    );
    let prng = Prng::new(input["seed"].as_u64());
    let mut sketch = Sketch {
        k: k as usize,
        plane,
        prng,
        random_offsets: input["random_offsets"].as_bool(),
        t: t.clone(),
        levels: vec![Vec::new()],
        bound: 0,
    };
    let mut seen: Vec<i64> = Vec::new(); // the whole stream, which the sketch exists to avoid keeping: for comparison only
    for &value in &stream {
        sketch.insert(value);
        seen.push(value);
        let count = seen.len();
        memory.add("stream", count, count);
        memory.add("sketch", count, sketch.size());
    }

    let mut ordered = seen.clone();
    ordered.sort();
    for percent in input["queries"].as_i64_vec() {
        let (value, point) = sketch.quantile(percent, n);
        let exact = ordered[((percent * n + 99) / 100 - 1) as usize];
        let left = value as f64;
        let right = exact as f64;
        sketch.plane.path("sketch answer", &[(left, -0.5), (left, top)], false, "path");
        sketch.plane.path("exact answer", &[(right, -0.5), (right, top)], false, "target");
        sketch.plane.probe(point);
        let estimated = sketch.rank(value);
        let true_rank = seen.iter().filter(|&&v| v <= value).count() as i64;
        t.note(format!(
            "p{percent}: the sketch says {value}, exactly it is {exact}. Rank of {value}: {estimated} in the sketch, {true_rank} in the stream, off by {} (bound {})",
            (estimated - true_rank).abs(),
            sketch.bound
        ));
    }
    t.note(format!("{n} items seen, {} stored", sketch.size()));
}
