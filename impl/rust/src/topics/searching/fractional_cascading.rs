//! Fractional cascading: search several sorted lists for the same value with one binary search, then a
//! constant amount of work per list, by copying every second value of each list into the list above.

use algoviz::prelude::*;

/// One augmented list: the native values of its own list merged with every second value of the level below.
/// values[p] is the value at position p; native[p] says whether it came from this level's own list.
/// first_native[p] is the index, in the level's own list, of the first native value at or after position p.
/// bridge[p] is the position in the level below of the first promoted copy at or after p (or the end).
/// Both have one more entry than values, for a search that runs off the end.
struct Level {
    values: Vec<i64>,
    native: Vec<bool>,
    source: Vec<i64>, // where a promoted copy came from in the level below; -1 for natives
    first_native: Vec<usize>,
    bridge: Vec<usize>,
    natives: usize,
}

impl Level {
    fn new(own: &[i64], below: Option<&Level>) -> Level {
        let mut level = Level {
            values: Vec::new(),
            native: Vec::new(),
            source: Vec::new(),
            first_native: Vec::new(),
            bridge: Vec::new(),
            natives: 0,
        };
        let mut promoted: Vec<usize> = Vec::new();
        if let Some(below) = below {
            for s in (1..below.values.len()).step_by(2) {
                promoted.push(s);
            }
        }
        let mut i = 0;
        let mut j = 0;
        while i < own.len() || j < promoted.len() {
            if j == promoted.len() || (i < own.len() && own[i] <= below.unwrap().values[promoted[j]]) {
                level.values.push(own[i]);
                level.native.push(true);
                level.source.push(-1);
                i += 1;
            } else {
                level.values.push(below.unwrap().values[promoted[j]]);
                level.native.push(false);
                level.source.push(promoted[j] as i64);
                j += 1;
            }
        }
        let below_size = below.map_or(0, |b| b.values.len());
        let mut copies = 0;
        for p in 0..=level.values.len() {
            level.first_native.push(level.natives);
            level.bridge.push((2 * copies + 1).min(below_size));
            if p < level.values.len() {
                if level.native[p] {
                    level.natives += 1;
                } else {
                    copies += 1;
                }
            }
        }
        level
    }

    fn size(&self) -> usize {
        self.values.len()
    }
}

/// The augmented lists, from the bottom up: the last list as it is, each one above merged with every
/// second value of the one below.
fn build(lists: &[Vec<i64>]) -> Vec<Level> {
    let mut levels: Vec<Level> = Vec::with_capacity(lists.len());
    for k in (0..lists.len()).rev() {
        let level = Level::new(&lists[k], levels.last());
        levels.push(level);
    }
    levels.reverse();
    levels
}

/// The mark a node has between queries: promoted copies stand out, native values do not.
fn base(level: &Level, p: usize) -> &'static str {
    if level.native[p] { "idle" } else { "frontier" }
}

/// The position of the first promoted copy at or after p.
fn bridge_from(level: &Level, mut p: usize) -> usize {
    while level.native[p] {
        p += 1;
    }
    p
}

/// The position in the augmented list of the native value with this index in the level's own list.
fn native_position(level: &Level, mut index: usize) -> usize {
    for p in 0..level.size() {
        if level.native[p] {
            if index == 0 {
                return p;
            }
            index -= 1;
        }
    }
    level.size()
}

/// For each list, the index of its first value >= x (its length if there is none).
fn search_all(
    levels: &[Level],
    g: &TracedGraph,
    first: &[usize],
    answers: &mut TracedGrid,
    t: &Tracer,
    query: usize,
    x: i64,
) -> Vec<usize> {
    t.set("x", x);
    let mut found = Vec::new();
    let mut nodes: Vec<(usize, usize)> = Vec::new(); // (level, position) of every node whose mark changed, to put back
    let mut bridges: Vec<(usize, usize)> = Vec::new(); // (level, position) of every bridge followed
    // One binary search, in the top augmented list only.
    let top = &levels[0];
    let mut lo = 0;
    let mut hi = top.size();
    while lo < hi {
        let mid = lo + (hi - lo) / 2;
        g.mark_node(first[0] + mid, "active");
        if top.values[mid] < x {
            lo = mid + 1;
        } else {
            hi = mid;
        }
        g.mark_node(first[0] + mid, base(top, mid));
    }
    let mut p = lo;
    for k in 0..levels.len() {
        let level = &levels[k];
        if k > 0 {
            // Follow the bridge down: the first value >= x in this level is at d or just before it.
            let above = &levels[k - 1];
            let d = above.bridge[p];
            if d < level.size() {
                let copy = bridge_from(above, p);
                g.mark_edge(first[k - 1] + copy, first[k] + d, "path");
                bridges.push((k - 1, copy));
            }
            p = d;
            if d > 0 {
                g.mark_node(first[k] + d - 1, "active");
                if level.values[d - 1] >= x {
                    p = d - 1; // its mark changes again just below
                } else {
                    g.mark_node(first[k] + d - 1, base(level, d - 1));
                }
            }
        }
        let answer = level.first_native[p];
        found.push(answer);
        let at = native_position(level, answer);
        if p < level.size() && p != at {
            g.mark_node(first[k] + p, "pivot");
            nodes.push((k, p));
        }
        if answer < level.natives {
            g.mark_node(first[k] + at, "path");
            nodes.push((k, at));
            answers.set(k, query, level.values[at]);
        } else {
            answers.set_text(k, query, "none");
        }
    }
    // Put the picture back for the next query.
    for &(k, q) in &bridges {
        g.mark_edge(first[k] + q, first[k + 1] + levels[k].source[q] as usize, "tree");
    }
    for &(k, q) in &nodes {
        g.mark_node(first[k] + q, base(&levels[k], q));
    }
    found
}

/// Each augmented list as a row of nodes, top to bottom, joined left to right; each promoted copy joined
/// by a bridge to the value it copies in the row below.
fn graph_spec(levels: &[Level]) -> Json {
    let mut widest = 0;
    for level in levels {
        widest = widest.max(level.size());
    }
    let mut nodes: Vec<Json> = Vec::new();
    let mut edges: Vec<Json> = Vec::new();
    let mut first = 0;
    let count = levels.len();
    for k in 0..count {
        let size = levels[k].size();
        for p in 0..size {
            let x = (p as f64 + 0.5 + (widest - size) as f64 / 2.0) / widest as f64;
            let y = 0.1 + 0.8 * k as f64 / 1.max(count as i64 - 1) as f64;
            nodes.push(Json::object(vec![
                ("label", Json::from(levels[k].values[p].to_string())),
                ("x", Json::from(x)),
                ("y", Json::from(y)),
            ]));
            if p > 0 {
                edges.push(Json::from(vec![first + p - 1, first + p, 1]));
            }
        }
        if k > 0 {
            let above_first = first - levels[k - 1].size();
            for q in 0..levels[k - 1].size() {
                let source = levels[k - 1].source[q];
                if source >= 0 {
                    edges.push(Json::from(vec![above_first + q, first + source as usize, 1]));
                }
            }
        }
        first += size;
    }
    Json::object(vec![("directed", Json::from(false)), ("nodes", Json::Array(nodes)), ("edges", Json::Array(edges))])
}

/// For each query x, the index in each list of its first value >= x.
fn fractional_cascading(lists: &[Vec<i64>], queries: &[i64], t: &Tracer) -> Vec<Vec<usize>> {
    let levels = build(lists);
    t.legend("frontier", "Promoted copy");
    t.legend("tree", "Bridge");
    t.legend("pivot", "First value >= x");
    t.legend("path", "Answer");
    let g = t.graph("lists", &graph_spec(&levels));
    let mut first = Vec::new();
    let mut total = 0;
    for level in &levels {
        first.push(total);
        total += level.size();
    }
    let mut rows = Vec::new();
    for k in 0..lists.len() {
        rows.push(format!("list {}", k + 1));
    }
    let mut cols = Vec::new();
    for x in queries {
        cols.push(format!("x = {x}"));
    }
    let mut answers = t.table("answers", &rows, &cols);
    // Show how the structure was built, bottom up.
    let count = levels.len();
    t.note(format!("Row {count} is list {count} as it is; each row above adds copies of every second value below it"));
    for k in (0..count.saturating_sub(1)).rev() {
        t.note(format!("Row {}: list {} merged with every second value of row {}", k + 1, k + 1, k + 2));
        for q in 0..levels[k].size() {
            let source = levels[k].source[q];
            if source >= 0 {
                g.mark_node(first[k] + q, "frontier");
                g.mark_edge(first[k] + q, first[k + 1] + source as usize, "tree");
            }
        }
    }
    let mut results = Vec::new();
    for (query, &x) in queries.iter().enumerate() {
        t.note(format!(
            "Find the first value >= {x} in every list: binary search the top row, then follow bridges down"
        ));
        results.push(search_all(&levels, &g, &first, &mut answers, t, query, x));
    }
    results
}

pub fn run(input: &Json, t: &Tracer) {
    let mut lists = Vec::new();
    for list in input["lists"].as_array() {
        lists.push(list.as_i64_vec());
    }
    fractional_cascading(&lists, &input["queries"].as_i64_vec(), t);
}
