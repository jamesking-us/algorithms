//! DBSCAN: grow each cluster outward from points with enough close neighbours; what no cluster reaches is noise.

use algoviz::prelude::*;

/// What is known of a point.
#[derive(Clone, Copy, PartialEq)]
enum Label {
    Unvisited,
    Noise,
    Cluster(usize),
}

/// Every point within eps of point p, p itself included, in input order.
fn neighbours(plane: &TracedPlane, points: &[usize], p: usize, eps: f64) -> Vec<usize> {
    let mut near = Vec::new();
    for (q, &point) in points.iter().enumerate() {
        let dx = plane.x(point) - plane.x(points[p]);
        let dy = plane.y(point) - plane.y(points[p]);
        if dx * dx + dy * dy <= eps * eps {
            near.push(q);
        }
    }
    near
}

/// Positions around a circle, close enough together to draw it.
fn circle(cx: f64, cy: f64, radius: f64) -> Vec<(f64, f64)> {
    let sides = 40;
    let mut around = Vec::new();
    for s in 0..sides {
        let angle = 2.0 * fmath::PI * s as f64 / sides as f64;
        around.push((cx + radius * fmath::cos(angle), cy + radius * fmath::sin(angle)));
    }
    around
}

/// One run of DBSCAN over the points of a plane.
struct Dbscan<'a> {
    plane: &'a TracedPlane,
    queue: &'a mut TracedQueue<usize>,
    t: &'a Tracer,
    points: Vec<usize>,
    eps: f64,
    min_points: usize,
    labels: Vec<Label>, // the cluster of each point, or noise
    core: Vec<bool>,
    clusters: usize,
}

impl<'a> Dbscan<'a> {
    fn new(
        plane: &'a TracedPlane,
        queue: &'a mut TracedQueue<usize>,
        t: &'a Tracer,
        points: Vec<usize>,
        eps: f64,
        min_points: usize,
    ) -> Dbscan<'a> {
        let n = points.len();
        Dbscan {
            plane,
            queue,
            t,
            points,
            eps,
            min_points,
            labels: vec![Label::Unvisited; n],
            core: vec![false; n],
            clusters: 0,
        }
    }

    /// Label every point with its cluster, or as noise.
    fn cluster(&mut self) -> &[Label] {
        for p in 0..self.points.len() {
            if self.labels[p] != Label::Unvisited {
                continue;
            }
            let Some(near) = self.dense_around(p) else {
                self.labels[p] = Label::Noise; // for now: a cluster found later may still reach it
                self.plane.mark(self.points[p], "rejected");
                continue;
            };
            // A core point that belongs to no cluster yet starts a new one.
            let cluster = self.clusters;
            self.clusters += 1;
            self.t.set("clusters", self.clusters);
            self.labels[p] = Label::Cluster(cluster);
            self.plane.group(self.points[p], cluster);
            self.claim(&near, cluster);
            while !self.queue.is_empty() {
                let q = self.queue.pop();
                self.plane.mark(self.points[q], "idle");
                if let Some(near) = self.dense_around(q) {
                    self.claim(&near, cluster); // a core point: the cluster grows through it
                }
            }
        }
        &self.labels
    }

    fn is_core(&self, p: usize) -> bool {
        self.core[p]
    }

    /// Count the points within eps of p. With at least min_points, p is a core point: return them. Otherwise nothing.
    fn dense_around(&mut self, p: usize) -> Option<Vec<usize>> {
        let centre = self.points[p];
        let reach = format!("reach of point {p}");
        self.plane.path(&reach, &circle(self.plane.x(centre), self.plane.y(centre), self.eps), true, None);
        let near = neighbours(self.plane, &self.points, p, self.eps);
        let count = near.len();
        self.t.set("neighbours", count);
        if count < self.min_points {
            self.plane.path(&reach, &[], false, None);
            return None;
        }
        self.core[p] = true;
        Some(near)
    }

    /// The neighbours of a core point belong to its cluster. Those not seen before will be examined in turn.
    fn claim(&mut self, near: &[usize], cluster: usize) {
        for &q in near {
            if self.labels[q] == Label::Noise {
                // Seen before and found not to be a core point: it joins as a border point, and the search stops there.
                self.labels[q] = Label::Cluster(cluster);
                self.plane.mark(self.points[q], "idle");
                self.plane.group(self.points[q], cluster);
            } else if self.labels[q] == Label::Unvisited {
                self.labels[q] = Label::Cluster(cluster);
                self.plane.group(self.points[q], cluster);
                self.plane.mark(self.points[q], "frontier");
                self.queue.push(q);
            }
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("data", &input["plane"]);
    let mut points = Vec::new();
    for item in input["points"].as_array() {
        points.push(plane.add(item[0].as_f64(), item[1].as_f64()));
    }
    let mut queue = t.queue("to visit");
    let eps = input["eps"].as_f64();
    let min_points = input["min_points"].as_usize();
    t.set("eps", eps);
    t.set("min_points", min_points);
    let n = points.len();
    let mut search = Dbscan::new(&plane, &mut queue, t, points, eps, min_points);
    let labels = search.cluster().to_vec();
    let mut core = 0;
    let mut border = 0;
    let mut noise = 0;
    for p in 0..n {
        if search.is_core(p) {
            core += 1;
        } else if labels[p] == Label::Noise {
            noise += 1;
        } else {
            border += 1;
        }
    }
    t.set("neighbours", Json::Null);
    t.set("core points", core);
    t.set("border points", border);
    t.set("noise points", noise);
}
