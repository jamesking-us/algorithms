//! RRT motion planning: grow a tree from the start through free space by repeatedly picking a random
//! point, finding the tree node nearest to it and taking one short step from that node towards the point.
//! A step that would cross an obstacle is thrown away. When a node lands near the goal, the route is read
//! back through the parents.

use algoviz::prelude::*;

type Rectangle = Vec<f64>; // x_min, y_min, x_max, y_max

/// Newton's method, written out so that every language computes the same digits: start above the
/// root and step down until the steps stop getting smaller.
fn square_root(x: f64) -> f64 {
    if x <= 0.0 {
        return 0.0;
    }
    let mut root = if x > 1.0 { x } else { 1.0 };
    loop {
        let closer = 0.5 * (root + x / root);
        if closer >= root {
            return root;
        }
        root = closer;
    }
}

/// One pair of opposite sides: narrow the interval of s for which a + s (b - a) lies between them.
/// False if the interval becomes empty.
fn clip(start: f64, delta: f64, low: f64, high: f64, enter: &mut f64, leave: &mut f64) -> bool {
    if delta == 0.0 {
        return !(start < low || start > high); // parallel to these sides: inside them or outside
    }
    let mut first = (low - start) / delta;
    let mut second = (high - start) / delta;
    if first > second {
        std::mem::swap(&mut first, &mut second);
    }
    if first > *enter {
        *enter = first;
    }
    if second < *leave {
        *leave = second;
    }
    *enter <= *leave
}

/// Whether the segment from a to b touches a rectangle. The segment is a + s (b - a) for s from 0 to 1;
/// each pair of opposite sides admits an interval of s, and the segment touches the rectangle exactly
/// when the two intervals and [0, 1] have a point in common.
fn crosses(ax: f64, ay: f64, bx: f64, by: f64, rect: &Rectangle) -> bool {
    let mut enter = 0.0;
    let mut leave = 1.0;
    if !clip(ax, bx - ax, rect[0], rect[2], &mut enter, &mut leave) {
        return false;
    }
    clip(ay, by - ay, rect[1], rect[3], &mut enter, &mut leave)
}

/// A length rounded to one decimal place, for showing.
fn one_place(value: f64) -> f64 {
    ((value * 10.0 + 0.5) as i64) as f64 / 10.0
}

/// The tree being grown: every node is a point with a parent, and the start is node 0.
struct Tree<'a> {
    plane: &'a mut TracedPlane,
    obstacles: &'a [Rectangle],
    goal: Vec<f64>,
    step: f64,
    goal_radius: f64,
    goal_bias: f64,
    prng: &'a mut Prng,
    t: &'a Tracer,
    x: Vec<f64>,
    y: Vec<f64>,
    parent: Vec<Option<usize>>,
    samples: i64,
    blocked: i64,
    point: Vec<usize>,    // the plane's number for each node
    probe: Option<usize>, // the plane's number for the sample being shown, once there is one
}

impl<'a> Tree<'a> {
    #[allow(clippy::too_many_arguments)]
    fn new(
        plane: &'a mut TracedPlane,
        obstacles: &'a [Rectangle],
        start: &[f64],
        goal: &[f64],
        step: f64,
        goal_radius: f64,
        goal_bias: f64,
        prng: &'a mut Prng,
        t: &'a Tracer,
    ) -> Tree<'a> {
        for (k, rect) in obstacles.iter().enumerate() {
            plane.path(
                &format!("obstacle {}", k + 1),
                &[(rect[0], rect[1]), (rect[2], rect[1]), (rect[2], rect[3]), (rect[0], rect[3])],
                true,
                "visited",
            );
        }
        let first = plane.add_with(start[0], start[1], "start", "dot");
        plane.mark(first, "pivot");
        let goal_point = plane.add_with(goal[0], goal[1], "goal", "dot");
        plane.mark(goal_point, "target");
        Tree {
            plane,
            obstacles,
            goal: goal.to_vec(),
            step,
            goal_radius,
            goal_bias,
            prng,
            t,
            x: vec![start[0]],
            y: vec![start[1]],
            parent: vec![None],
            samples: 0,
            blocked: 0,
            point: vec![first],
            probe: None,
        }
    }

    /// Extend the tree until a node is within reach of the goal. Returns that node, or None if the
    /// samples run out. The first `detail` rounds show the sample and the nearest node.
    fn grow(&mut self, max_samples: i64, detail: i64) -> Option<usize> {
        for _ in 0..max_samples {
            let detailed = self.samples < detail;
            let node = self.extend(detailed);
            if detailed {
                self.t.set("samples", self.samples);
            }
            if let Some(node) = node
                && self.reached(node)
            {
                return Some(node);
            }
            if detailed && self.samples == detail {
                self.hide_sample();
                self.t.note("Every round is the same. From here on only the nodes that are added are shown");
            }
        }
        None
    }

    /// Take the sample and the last blocked step off the picture.
    fn hide_sample(&mut self) {
        if let Some(probe) = self.probe {
            self.plane.remove(probe);
            self.probe = None;
            if self.blocked > 0 {
                self.plane.path("blocked", &[], false, None);
            }
        }
    }

    /// The nodes from the start to a node, read back through the parents.
    fn route(&self, node: usize) -> Vec<usize> {
        let mut nodes = Vec::new();
        let mut at = Some(node);
        while let Some(n) = at {
            nodes.push(n);
            at = self.parent[n];
        }
        nodes.reverse();
        nodes
    }

    /// A random point of the plane, or, with probability `goal_bias`, the goal itself.
    fn sample(&mut self) -> (f64, f64) {
        let towards_goal = self.prng.next_double() < self.goal_bias;
        if towards_goal {
            return (self.goal[0], self.goal[1]);
        }
        let u = self.prng.next_double();
        let v = self.prng.next_double();
        let plane = &self.plane;
        (plane.x_min() + u * (plane.x_max() - plane.x_min()), plane.y_min() + v * (plane.y_max() - plane.y_min()))
    }

    /// The node closest to a point, by comparing squared distances; the earliest of equals.
    fn nearest(&self, px: f64, py: f64) -> usize {
        let (x, y) = (&self.x, &self.y);
        let mut best = 0;
        let mut best_distance = (x[0] - px) * (x[0] - px) + (y[0] - py) * (y[0] - py);
        for node in 1..x.len() {
            let distance = (x[node] - px) * (x[node] - px) + (y[node] - py) * (y[node] - py);
            if distance < best_distance {
                best = node;
                best_distance = distance;
            }
        }
        best
    }

    /// Whether the straight segment from a to b stays clear of every obstacle.
    fn free(&self, ax: f64, ay: f64, bx: f64, by: f64) -> bool {
        for rect in self.obstacles {
            if crosses(ax, ay, bx, by, rect) {
                return false;
            }
        }
        true
    }

    /// One round: sample, find the nearest node, step towards the sample. Returns the new node, or
    /// None if the step was blocked.
    fn extend(&mut self, detailed: bool) -> Option<usize> {
        self.samples += 1;
        let (sx, sy) = self.sample();
        let near = self.nearest(sx, sy);
        if detailed {
            let probe = match self.probe {
                None => {
                    let probe = self.plane.add_with(sx, sy, "sample", "diamond");
                    self.plane.mark(probe, "active");
                    self.probe = Some(probe);
                    probe
                }
                Some(probe) => {
                    self.plane.move_to(probe, sx, sy);
                    probe
                }
            };
            self.plane.pair(probe, self.point[near]);
        }
        let dx = sx - self.x[near];
        let dy = sy - self.y[near];
        let squared = dx * dx + dy * dy;
        if squared == 0.0 {
            return None; // the sample is a node already
        }
        let mut nx = sx;
        let mut ny = sy;
        if squared > self.step * self.step {
            let scale = self.step / square_root(squared);
            nx = self.x[near] + dx * scale;
            ny = self.y[near] + dy * scale;
        }
        if !self.free(self.x[near], self.y[near], nx, ny) {
            self.blocked += 1;
            if detailed {
                self.plane.path("blocked", &[(self.x[near], self.y[near]), (nx, ny)], false, "frontier");
            }
            return None;
        }
        self.x.push(nx);
        self.y.push(ny);
        self.parent.push(Some(near));
        let added = self.plane.add(nx, ny);
        self.point.push(added);
        let node = self.x.len() - 1;
        self.plane.path(&format!("edge {node}"), &[(self.x[near], self.y[near]), (nx, ny)], false, "tree");
        Some(node)
    }

    fn reached(&self, node: usize) -> bool {
        let dx = self.x[node] - self.goal[0];
        let dy = self.y[node] - self.goal[1];
        dx * dx + dy * dy <= self.goal_radius * self.goal_radius
    }
}

/// Grow a tree for the input's map and return the route found (empty if there is none).
fn plan(input: &Json, t: &Tracer) -> Vec<usize> {
    t.legend("visited", "Obstacle");
    t.legend("tree", "Tree");
    t.legend("pivot", "Start");
    t.legend("target", "Goal");
    t.legend("active", "Sample");
    t.legend("frontier", "Blocked step");
    t.legend("path", "Route");
    let mut plane = t.plane("space", &input["plane"]);
    let obstacles: Vec<Rectangle> = input["obstacles"].as_array().iter().map(|rect| rect.as_f64_vec()).collect();
    let mut prng = Prng::new(input["seed"].as_u64());
    let mut tree = Tree::new(
        &mut plane,
        &obstacles,
        &input["start"].as_f64_vec(),
        &input["goal"].as_f64_vec(),
        input["step"].as_f64(),
        input["goal_radius"].as_f64(),
        input["goal_bias"].as_f64(),
        &mut prng,
        t,
    );
    let last = tree.grow(input["max_samples"].as_i64(), input["detail"].as_i64());
    tree.hide_sample();
    t.set("samples", tree.samples);
    t.set("nodes", tree.x.len());
    t.set("blocked steps", tree.blocked);
    let Some(last) = last else {
        t.note(format!(
            "No node came within reach of the goal in {} samples: that is no proof that there is no route",
            tree.samples
        ));
        return Vec::new();
    };
    let nodes = tree.route(last);
    let mut length = 0.0;
    let mut line = Vec::new();
    let mut points = Vec::new();
    for k in 0..nodes.len() {
        let node = nodes[k];
        line.push((tree.x[node], tree.y[node]));
        if k > 0 {
            let before = nodes[k - 1];
            let dx = tree.x[node] - tree.x[before];
            let dy = tree.y[node] - tree.y[before];
            length += square_root(dx * dx + dy * dy);
            points.push(tree.point[node]);
        }
    }
    let samples = tree.samples;
    plane.path("route", &line, false, "path");
    plane.mark_all(&points, "path");
    t.set("route length", one_place(length));
    t.note(format!(
        "A node is within reach of the goal after {} samples. Its parents lead back to the start: a route of {} steps",
        samples,
        nodes.len() - 1
    ));
    nodes
}

pub fn run(input: &Json, t: &Tracer) {
    plan(input, t);
}
