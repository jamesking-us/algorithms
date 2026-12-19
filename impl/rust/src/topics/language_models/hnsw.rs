//! HNSW: an index for approximate nearest-neighbour search. Every point is linked to a few near
//! neighbours in layer 0, and a random few points are also linked in sparser layers above. A search
//! hops greedily through the upper layers, then explores layer 0 with a small beam.

use algoviz::prelude::*;

const NAMES: &[u8] = b"ABCDEFGHIJKLMNOPQRSTUVWXYZ";

fn name_of(p: usize) -> String {
    (NAMES[p] as char).to_string()
}

/// A link's name, the same whichever end it is seen from.
fn link_name(a: usize, b: usize) -> String {
    format!("{}-{}", name_of(a.min(b)), name_of(a.max(b)))
}

/// A hierarchical navigable small world graph over points in the plane.
///
/// A point has at most `m` links in each upper layer and 2 x m in layer 0. Links go both ways.
struct Hnsw {
    t: Tracer,
    m: i64,
    ef_construction: usize,
    prng: Prng,
    planes: Vec<TracedPlane>,
    xs: Vec<f64>,
    ys: Vec<f64>,
    links: Vec<Vec<Vec<usize>>>, // links[layer][p]: p's neighbours there
    dot: Vec<Vec<i64>>,          // dot[layer][p]: p's number on that layer's plane
    entry: Option<usize>,        // where every search starts: a point of the top layer in use
    top: i64,                    // the top layer in use
    far: Vec<f64>,               // squared distance from the query of the search in progress, or -1
    marker: Vec<i64>,            // the query's dot on each plane
    measured: i64,
}

impl Hnsw {
    fn new(t: &Tracer, extent: i64, layers: usize, m: i64, ef_construction: usize, prng: Prng) -> Hnsw {
        let mut planes = Vec::new();
        // One plane for each layer, the top layer first. Each is the square from 0 to `extent`.
        for layer in (0..layers).rev() {
            let name = format!("layer {layer}");
            let spec = Json::object(vec![
                ("x_min", Json::from(0)),
                ("x_max", Json::from(extent)),
                ("y_min", Json::from(0)),
                ("y_max", Json::from(extent)),
                ("x_label", Json::from(name.as_str())),
            ]);
            planes.insert(0, t.plane(&name, &spec));
        }
        Hnsw {
            t: t.clone(),
            m,
            ef_construction,
            prng,
            planes,
            xs: Vec::new(),
            ys: Vec::new(),
            links: vec![Vec::new(); layers],
            dot: vec![Vec::new(); layers],
            entry: None,
            top: -1,
            far: Vec::new(),
            marker: vec![-1; layers],
            measured: 0,
        }
    }

    fn size(&self) -> usize {
        self.xs.len()
    }

    /// Add a point: toss for its top layer, find its nearest neighbours in each of its layers, link to them.
    fn insert(&mut self, x: f64, y: f64) -> usize {
        let p = self.size();
        self.xs.push(x);
        self.ys.push(y);
        let level = self.toss_level();
        for layer in 0..self.planes.len() {
            self.links[layer].push(Vec::new());
            self.dot[layer].push(-1);
        }
        for layer in (0..=level).rev() {
            self.dot[layer][p] = self.planes[layer].add_with(x, y, name_of(p).as_str(), "dot") as i64;
        }
        let Some(entry) = self.entry else {
            self.entry = Some(p);
            self.top = level as i64;
            return p;
        };

        self.far = vec![-1.0; self.xs.len()];
        let mut nearest = vec![entry];
        self.t.pause(); // the searches of an insertion are not shown; the query at the end is shown in full
        let mut layer = self.top;
        while layer > level as i64 {
            nearest = self.search_layer(x, y, &nearest, 1, layer as usize);
            layer -= 1;
        }
        self.t.resume();
        for layer in (0..=level.min(self.top as usize)).rev() {
            self.t.pause();
            nearest = self.search_layer(x, y, &nearest, self.ef_construction, layer);
            self.t.resume();
            for &e in nearest.iter().take(self.m as usize) {
                self.connect(p, e, layer);
            }
        }
        if level as i64 > self.top {
            self.entry = Some(p);
            self.top = level as i64;
        }
        p
    }

    /// The up to `ef` nearest points the index finds for the query, nearest first.
    fn search(&mut self, qx: f64, qy: f64, ef: usize) -> Vec<usize> {
        self.far = vec![-1.0; self.xs.len()];
        self.measured = 0;
        for layer in (0..=self.top as usize).rev() {
            self.marker[layer] = self.planes[layer].add_with(qx, qy, "q", "diamond") as i64;
            self.planes[layer].mark(self.marker[layer], "target");
        }
        let mut nearest = vec![self.entry.unwrap()];
        for layer in (1..=self.top as usize).rev() {
            nearest = self.search_layer(qx, qy, &nearest, 1, layer);
        }
        self.search_layer(qx, qy, &nearest, ef, 0)
    }

    /// The squared distance between two points of the index.
    fn between(&self, a: usize, b: usize) -> f64 {
        let dx = self.xs[a] - self.xs[b];
        let dy = self.ys[a] - self.ys[b];
        dx * dx + dy * dy
    }

    /// Work out how far point p is from the query, unless this search has done so already.
    fn measure(&mut self, p: usize, qx: f64, qy: f64, layer: usize) {
        if self.far[p] >= 0.0 {
            return;
        }
        let dx = self.xs[p] - qx;
        let dy = self.ys[p] - qy;
        self.far[p] = dx * dx + dy * dy;
        self.measured += 1;
        self.planes[layer].pair(self.marker[layer], self.dot[layer][p]);
        self.t.set("distances measured", self.measured);
    }

    /// Is a nearer the query than b? Of two equally near, the one added first counts as nearer.
    fn nearer(&self, a: usize, b: usize) -> bool {
        self.far[a] < self.far[b] || (self.far[a] == self.far[b] && a < b)
    }

    /// Insert p into a list kept nearest first.
    fn put_in_order(&self, items: &mut Vec<usize>, p: usize) {
        let mut place = items.len();
        while place > 0 && self.nearer(p, items[place - 1]) {
            place -= 1;
        }
        items.insert(place, p);
    }

    /// The up to `ef` nearest points to the query that a walk from `entries` finds in one layer, nearest first.
    ///
    /// `beam` holds the best found so far and `candidates` the points whose links are still to
    /// be followed. With ef = 1 this is a greedy walk: move to a nearer neighbour until there is none.
    fn search_layer(&mut self, qx: f64, qy: f64, entries: &[usize], ef: usize, layer: usize) -> Vec<usize> {
        let mut seen = vec![false; self.xs.len()];
        let mut beam = Vec::new();
        let mut candidates = Vec::new();
        for &p in entries {
            self.measure(p, qx, qy, layer);
            seen[p] = true;
            self.put_in_order(&mut beam, p);
            self.put_in_order(&mut candidates, p);
            self.planes[layer].mark(self.dot[layer][p], "frontier");
        }
        while !candidates.is_empty() {
            let c = candidates.remove(0);
            if beam.len() >= ef && self.nearer(beam[beam.len() - 1], c) {
                break; // every point still waiting is farther than the worst of the beam
            }
            self.planes[layer].mark(self.dot[layer][c], "active");
            let neighbours = self.links[layer][c].clone();
            for e in neighbours {
                if seen[e] {
                    continue;
                }
                seen[e] = true;
                self.measure(e, qx, qy, layer);
                if beam.len() < ef || self.nearer(e, beam[beam.len() - 1]) {
                    self.put_in_order(&mut beam, e);
                    self.put_in_order(&mut candidates, e);
                    self.planes[layer].mark(self.dot[layer][e], "frontier");
                    if beam.len() > ef {
                        let dropped = beam.pop().unwrap();
                        if dropped != c {
                            self.planes[layer].mark(self.dot[layer][dropped], "visited");
                        }
                    }
                } else {
                    self.planes[layer].mark(self.dot[layer][e], "visited");
                }
            }
            let kept = beam.contains(&c);
            self.planes[layer].mark(self.dot[layer][c], if kept { "frontier" } else { "visited" });
        }
        beam
    }

    /// The top layer of a new point: one layer higher with probability 1/m, again and again.
    fn toss_level(&mut self) -> usize {
        let mut level = 0;
        while level < self.planes.len() - 1 && self.prng.next_int(self.m) == 0 {
            level += 1;
        }
        level
    }

    fn capacity(&self, layer: usize) -> usize {
        if layer == 0 { 2 * self.m as usize } else { self.m as usize }
    }

    fn link(&mut self, a: usize, b: usize, layer: usize) {
        self.links[layer][a].push(b);
        self.links[layer][b].push(a);
        self.planes[layer].path(&link_name(a, b), &[(self.xs[a], self.ys[a]), (self.xs[b], self.ys[b])], false, None);
    }

    fn unlink(&mut self, a: usize, b: usize, layer: usize) {
        let from_a = &mut self.links[layer][a];
        let at = from_a.iter().position(|&x| x == b).unwrap();
        from_a.remove(at);
        let from_b = &mut self.links[layer][b];
        let at = from_b.iter().position(|&x| x == a).unwrap();
        from_b.remove(at);
        self.planes[layer].path(&link_name(a, b), &[], false, None);
    }

    /// Link the new point p to e. If e then has too many links, it gives up its longest one.
    fn connect(&mut self, p: usize, e: usize, layer: usize) {
        self.link(p, e, layer);
        if self.links[layer][e].len() > self.capacity(layer) {
            let mut longest = self.links[layer][e][0];
            for &other in &self.links[layer][e] {
                if self.between(e, other) >= self.between(e, longest) {
                    longest = other;
                }
            }
            self.unlink(e, longest, layer);
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "In the beam");
    t.legend("active", "Following its links");
    t.legend("visited", "Measured and passed over");
    t.legend("path", "Answer");
    t.legend("done", "True nearest, missed");
    t.legend("target", "Query");
    let prng = Prng::new(input["seed"].as_i64() as u64);
    let mut index = Hnsw::new(
        t,
        input["extent"].as_i64(),
        input["layers"].as_usize(),
        input["m"].as_i64(),
        input["ef_construction"].as_usize(),
        prng,
    );
    for point in input["points"].as_array() {
        index.insert(point[0].as_f64(), point[1].as_f64());
    }
    t.set("points", index.size());
    if index.entry.is_none() {
        return;
    }

    let qx = input["query"][0].as_f64();
    let qy = input["query"][1].as_f64();
    let ef = input["ef"].as_usize();
    t.set("ef", ef);
    let found = index.search(qx, qy, ef);
    let answer = found[0];
    index.planes[0].mark(index.dot[0][answer], "path");

    // Brute force for comparison: measure every point. Only a strictly nearer one counts as a miss.
    let mut truth = answer;
    for p in 0..index.size() {
        let dp = (index.xs[p] - qx) * (index.xs[p] - qx) + (index.ys[p] - qy) * (index.ys[p] - qy);
        let dt = (index.xs[truth] - qx) * (index.xs[truth] - qx) + (index.ys[truth] - qy) * (index.ys[truth] - qy);
        if dp < dt {
            truth = p;
        }
    }
    t.set("brute force measures", index.size());
    if truth == answer {
        t.note(format!(
            "{} is the true nearest neighbour, found after measuring {} of {} points",
            name_of(answer),
            index.measured,
            index.size()
        ));
    } else {
        index.planes[0].mark(index.dot[0][truth], "done");
        t.note(format!(
            "The search settled on {}, but {} is nearer: no link led from the beam to it",
            name_of(answer),
            name_of(truth)
        ));
    }
}
