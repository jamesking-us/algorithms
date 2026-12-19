//! A k-d tree in two dimensions: split at the median on x, then on y, and search by pruning whole cells.

use algoviz::prelude::*;

const X: usize = 0;
const STEPS: usize = 36; // corners of the polygon drawn for a circle
const TURN: f64 = std::f64::consts::TAU / STEPS as f64;

type Box2 = [i64; 4]; // x_lo, y_lo, x_hi, y_hi
type Line = Vec<(f64, f64)>;

/// A position in the plane.
fn at(x: i64, y: i64) -> (f64, f64) {
    (x as f64, y as f64)
}

/// Point names: A, B, ..., Z, then A1, B1, ...
fn name(i: usize) -> String {
    let letter = ((b'A' + (i % 26) as u8) as char).to_string();
    if i < 26 { letter } else { format!("{letter}{}", i / 26) }
}

/// A circle around (cx, cy) through (px, py), as a polygon: no square root is needed.
fn circle(cx: f64, cy: f64, px: f64, py: f64) -> Line {
    let dx = px - cx;
    let dy = py - cy;
    let mut corners = Line::new();
    for k in 0..STEPS {
        let c = fmath::cos(k as f64 * TURN);
        let s = fmath::sin(k as f64 * TURN);
        corners.push((cx + (dx * c - dy * s), cy + (dx * s + dy * c)));
    }
    corners
}

/// Points in a 2-d tree. A node at even depth splits its cell with a vertical line through its
/// point and compares x; a node at odd depth splits with a horizontal line and compares y. Points
/// on the low side of the line (equal coordinates included) are in the left subtree, points on
/// the high side in the right subtree.
struct KdTree {
    t: Tracer,
    plane: TracedPlane,
    xs: Vec<i64>,
    ys: Vec<i64>,
    nodes: TracedNodes,
    root: Option<Node>,
    point: Vec<usize>, // the point each node holds, by node number
    axis: Vec<usize>,  // the coordinate each node compares
    line: Vec<Line>,   // each node's splitting line, for drawing
    measured: i64,
    pruned: usize,
    best: Option<usize>,
    best_d2: i64,
}

impl KdTree {
    fn new(t: &Tracer, plane: TracedPlane, xs: Vec<i64>, ys: Vec<i64>) -> KdTree {
        KdTree {
            t: t.clone(),
            plane,
            xs,
            ys,
            nodes: t.nodes("tree", "tree"),
            root: None,
            point: Vec::new(),
            axis: Vec::new(),
            line: Vec::new(),
            measured: 0,
            pruned: 0,
            best: None,
            best_d2: 0,
        }
    }

    fn coord(&self, p: usize, axis: usize) -> i64 {
        if axis == X { self.xs[p] } else { self.ys[p] }
    }

    // -- building ---------------------------------------------------------------------

    /// Build the tree over the points. `bounds` is the plane: x_lo, y_lo, x_hi, y_hi.
    fn build(&mut self, points: &[usize], bounds: &Box2) {
        self.root = self.build_cell(points, 0, bounds, None, "");
        self.nodes.pointer("root", self.root);
    }

    // -- nearest neighbour ------------------------------------------------------------

    /// The point nearest to (qx, qy), which is point `q` of the plane. Squared distances only.
    fn nearest(&mut self, q: usize, qx: i64, qy: i64) -> Option<usize> {
        self.best = None;
        self.best_d2 = 0;
        self.nearest_in(self.root, q, qx, qy);
        self.nodes.drop("cur");
        self.best
    }

    // -- range search -----------------------------------------------------------------

    /// Every point inside the rectangle x_lo, y_lo, x_hi, y_hi, edges included.
    fn search(&mut self, bounds: &Box2) -> Vec<usize> {
        let mut found = Vec::new();
        self.search_in(self.root, bounds, &mut found);
        self.nodes.drop("cur");
        found
    }

    /// Make the subtree for the points in one cell and hang it from `parent` on `side`.
    fn build_cell(
        &mut self,
        points: &[usize],
        depth: usize,
        bounds: &Box2,
        parent: Option<Node>,
        side: &str,
    ) -> Option<Node> {
        if points.is_empty() {
            return None;
        }
        let axis = depth % 2;
        self.plane.mark_all(points, "frontier");
        // The median in this coordinate; ties are broken by the other coordinate, then by number.
        let mut ordered = points.to_vec();
        ordered.sort_by_key(|&a| (self.coord(a, axis), self.coord(a, 1 - axis), a));
        let middle = ordered.len() / 2;
        let p = ordered[middle];
        self.plane.mark(p, "pivot");
        let [x_lo, y_lo, x_hi, y_hi] = *bounds;
        let line: Line;
        let low_box: Box2;
        let high_box: Box2;
        if axis == X {
            line = vec![at(self.xs[p], y_lo), at(self.xs[p], y_hi)];
            low_box = [x_lo, y_lo, self.xs[p], y_hi];
            high_box = [self.xs[p], y_lo, x_hi, y_hi];
        } else {
            line = vec![at(x_lo, self.ys[p]), at(x_hi, self.ys[p])];
            low_box = [x_lo, y_lo, x_hi, self.ys[p]];
            high_box = [x_lo, self.ys[p], x_hi, y_hi];
        }
        self.plane.path(&format!("split {}", name(p)), &line, false, None);

        let node = self.nodes.create_labelled(p, &name(p));
        self.nodes.note(node, if axis == X { "x" } else { "y" });
        self.point.push(p);
        self.axis.push(axis);
        self.line.push(line);
        if let Some(parent) = parent {
            self.nodes.set_child(parent, side, node);
        }
        self.plane.mark(p, "done");

        self.build_cell(&ordered[..middle], depth + 1, &low_box, Some(node), "left");
        self.build_cell(&ordered[middle + 1..], depth + 1, &high_box, Some(node), "right");
        Some(node)
    }

    fn distance2(&self, p: usize, qx: i64, qy: i64) -> i64 {
        let dx = self.xs[p] - qx;
        let dy = self.ys[p] - qy;
        dx * dx + dy * dy
    }

    fn nearest_in(&mut self, node: Option<Node>, q: usize, qx: i64, qy: i64) {
        let Some(node) = node else {
            return;
        };
        let p = self.point[node.id()];
        let axis = self.axis[node.id()];
        self.nodes.pointer("cur", node);
        self.plane.pair(q, p);
        let d2 = self.distance2(p, qx, qy);
        self.measured += 1;
        self.t.set("measured", self.measured);
        if self.best.is_none() || d2 < self.best_d2 {
            if let Some(best) = self.best {
                self.plane.mark(best, "visited");
            }
            self.best = Some(p);
            self.best_d2 = d2;
            self.plane.mark(p, "path");
            self.plane.path("best", &[at(qx, qy), at(self.xs[p], self.ys[p])], false, "path");
            self.plane.path(
                "reach",
                &circle(qx as f64, qy as f64, self.xs[p] as f64, self.ys[p] as f64),
                true,
                "frontier",
            );
            self.t.set("best", name(p));
            self.t.set("best d²", d2);
        } else {
            self.plane.mark(p, "visited");
        }
        self.nodes.mark(node, "visited");

        // Search the side of the line the query is on first: the best is most likely there.
        let gap = (if axis == X { qx } else { qy }) - self.coord(p, axis);
        let nearer = if gap < 0 { self.nodes.left(node) } else { self.nodes.right(node) };
        let farther = if gap < 0 { self.nodes.right(node) } else { self.nodes.left(node) };
        self.nearest_in(nearer, q, qx, qy);
        let Some(farther) = farther else {
            return;
        };
        // The far side can only hold a nearer point if the line is nearer than the best so far.
        self.nodes.pointer("cur", node);
        let split = format!("split {}", name(p));
        self.plane.path(&split, &self.line[node.id()], false, "active");
        let distance = gap.abs().to_string();
        if gap * gap < self.best_d2 {
            self.t.note(format!(
                "The line through {} is {distance} away: {distance}² = {} < {}, the best d², so a nearer point may lie beyond it",
                name(p),
                gap * gap,
                self.best_d2
            ));
            self.plane.path(&split, &self.line[node.id()], false, None);
            self.nearest_in(Some(farther), q, qx, qy);
        } else {
            self.t.note(format!(
                "The line through {} is {distance} away: {distance}² = {} ≥ {}, the best d², so skip everything beyond it",
                name(p),
                gap * gap,
                self.best_d2
            ));
            self.plane.path(&split, &self.line[node.id()], false, None);
            self.prune(Some(farther));
        }
    }

    fn search_in(&mut self, node: Option<Node>, bounds: &Box2, found: &mut Vec<usize>) {
        let Some(node) = node else {
            return;
        };
        let p = self.point[node.id()];
        let axis = self.axis[node.id()];
        let [x_lo, y_lo, x_hi, y_hi] = *bounds;
        self.nodes.pointer("cur", node);
        self.plane.probe(p);
        self.measured += 1;
        self.t.set("measured", self.measured);
        if x_lo <= self.xs[p] && self.xs[p] <= x_hi && y_lo <= self.ys[p] && self.ys[p] <= y_hi {
            found.push(p);
            self.plane.mark(p, "path");
            self.nodes.mark(node, "path");
            self.t.set("found", found.len());
        } else {
            self.plane.mark(p, "visited");
            self.nodes.mark(node, "visited");
        }
        // The left subtree is on the low side of the line, the right subtree on the high side.
        let c = self.coord(p, axis);
        let lo = if axis == X { x_lo } else { y_lo };
        let hi = if axis == X { x_hi } else { y_hi };
        if lo <= c {
            self.search_in(self.nodes.left(node), bounds, found);
        } else {
            self.prune(self.nodes.left(node));
        }
        if c <= hi {
            self.search_in(self.nodes.right(node), bounds, found);
        } else {
            self.prune(self.nodes.right(node));
        }
    }

    /// Skip a whole subtree: none of its points is looked at.
    fn prune(&mut self, node: Option<Node>) {
        let Some(node) = node else {
            return;
        };
        let mut skipped = Vec::new();
        self.collect(Some(node), &mut skipped);
        self.nodes.pointer("cur", node);
        self.nodes.mark(node, "rejected");
        self.plane.mark_all(&skipped, "rejected");
        self.pruned += skipped.len();
        self.t.set("skipped", self.pruned);
    }

    /// The points of a subtree, untraced.
    fn collect(&self, node: Option<Node>, out: &mut Vec<usize>) {
        let Some(node) = node else {
            return;
        };
        out.push(self.point[node.id()]);
        self.collect(self.nodes.left(node), out);
        self.collect(self.nodes.right(node), out);
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let spec = &input["plane"];
    let mut plane = t.plane("plane", spec);
    let mut xs = Vec::new();
    let mut ys = Vec::new();
    for point in input["points"].as_array() {
        xs.push(point[0].as_i64());
        ys.push(point[1].as_i64());
    }
    let mut points = Vec::new();
    for i in 0..xs.len() {
        points.push(plane.add_with(xs[i], ys[i], name(i).as_str(), "dot"));
    }
    let mut tree = KdTree::new(t, plane, xs, ys);
    tree.build(
        &points,
        &[spec["x_min"].as_i64(), spec["y_min"].as_i64(), spec["x_max"].as_i64(), spec["y_max"].as_i64()],
    );
    t.set("points", points.len());

    if input.contains("nearest") {
        let qx = input["nearest"][0].as_i64();
        let qy = input["nearest"][1].as_i64();
        tree.plane.mark_all(&points, "idle");
        let q = tree.plane.add_with(qx, qy, "q", "diamond");
        tree.plane.mark(q, "target");
        tree.nearest(q, qx, qy);
    }
    if input.contains("range") {
        let range = &input["range"];
        let bounds: Box2 = [range[0].as_i64(), range[1].as_i64(), range[2].as_i64(), range[3].as_i64()];
        tree.plane.mark_all(&points, "idle");
        tree.plane.path(
            "range",
            &[at(bounds[0], bounds[1]), at(bounds[2], bounds[1]), at(bounds[2], bounds[3]), at(bounds[0], bounds[3])],
            true,
            "target",
        );
        tree.search(&bounds);
    }
}
