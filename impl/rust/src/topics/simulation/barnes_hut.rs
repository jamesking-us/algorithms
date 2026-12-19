//! Barnes-Hut: a quadtree that knows the mass and centre of mass of every square, and a force computation that
//! treats a far-away square as one body.

use algoviz::prelude::*;

/// Body names: A, B, ..., Z, then A1, B1, ...
fn name(i: usize) -> String {
    let letter = ((b'A' + (i % 26) as u8) as char).to_string();
    if i < 26 { letter } else { format!("{}{}", letter, i / 26) }
}

fn at(x: i64, y: i64) -> (f64, f64) {
    (x as f64, y as f64)
}

/// A square of the plane, x <= px < x + size and y <= py < y + size, with the total mass of the bodies in it and
/// their mass-weighted coordinate sums (whole numbers, so the tree is exact). A leaf holds at most one body; a
/// square that has split holds none itself, and its four children cover it. Squares refer to each other by number.
#[derive(Clone)]
struct Square {
    x: i64,
    y: i64,
    size: i64,
    body: Option<usize>,
    mass: i64,
    mass_x: i64,
    mass_y: i64,
    children: Vec<usize>,
}

impl Square {
    fn corners(&self) -> Vec<(f64, f64)> {
        vec![
            at(self.x, self.y),
            at(self.x + self.size, self.y),
            at(self.x + self.size, self.y + self.size),
            at(self.x, self.y + self.size),
        ]
    }

    fn holds(&self, px: i64, py: i64) -> bool {
        self.x <= px && px < self.x + self.size && self.y <= py && py < self.y + self.size
    }
}

struct BarnesHut<'a> {
    t: Tracer,
    plane: &'a mut TracedPlane,
    xs: Vec<i64>,
    ys: Vec<i64>,
    masses: Vec<i64>,
    squares: Vec<Square>,
    target: usize,
    theta: f64,
    arrow: f64,
    ax: f64,
    ay: f64,
    interactions: i64,
}

impl<'a> BarnesHut<'a> {
    fn new(t: &Tracer, plane: &'a mut TracedPlane, xs: Vec<i64>, ys: Vec<i64>, masses: Vec<i64>, size: i64) -> Self {
        let mut tree = BarnesHut {
            t: t.clone(),
            plane,
            xs,
            ys,
            masses,
            squares: Vec::new(),
            target: 0,
            theta: 0.0,
            arrow: 0.0,
            ax: 0.0,
            ay: 0.0,
            interactions: 0,
        };
        tree.new_square(0, 0, size);
        tree
    }

    /// Walk down from the root, adding the body's mass to every square on the way, to an empty leaf. A leaf that
    /// already holds a body splits, and both carry on down until they are apart.
    fn insert(&mut self, b: usize) {
        let mut square = 0;
        loop {
            self.add_mass(square, b);
            if !self.squares[square].children.is_empty() {
                square = self.squares[square].children[self.quadrant(square, b)];
            } else if self.squares[square].body.is_none() {
                self.squares[square].body = Some(b);
                return;
            } else {
                self.split(square);
                square = self.squares[square].children[self.quadrant(square, b)];
            }
        }
    }

    /// The pull on the target: m * (dx, dy) / r^2 from every body, the two-dimensional law of gravity, with a
    /// far-away square standing in for all its bodies at their centre of mass.
    fn force(&mut self, target: usize, theta: f64, arrow: f64) -> (f64, f64) {
        self.target = target;
        self.theta = theta;
        self.arrow = arrow;
        self.ax = 0.0;
        self.ay = 0.0;
        self.interactions = 0;
        self.visit(0);
        (self.ax, self.ay)
    }

    fn new_square(&mut self, x: i64, y: i64, size: i64) -> usize {
        self.squares.push(Square { x, y, size, body: None, mass: 0, mass_x: 0, mass_y: 0, children: Vec::new() });
        let number = self.squares.len() - 1;
        self.draw("square", number, "rejected");
        number
    }

    /// Outline a square. The walk outlines the squares it opens or groups afresh, on top of the tree.
    fn draw(&self, kind: &str, square: usize, state: &str) {
        self.plane.path(&format!("{kind} {square}"), &self.squares[square].corners(), true, state);
    }

    /// Which child holds the body: 0 south-west, 1 south-east, 2 north-west, 3 north-east.
    fn quadrant(&self, square: usize, b: usize) -> usize {
        let s = &self.squares[square];
        let half = s.size / 2;
        let east = if self.xs[b] >= s.x + half { 1 } else { 0 };
        let north = if self.ys[b] >= s.y + half { 2 } else { 0 };
        east + north
    }

    fn add_mass(&mut self, square: usize, b: usize) {
        self.squares[square].mass += self.masses[b];
        self.squares[square].mass_x += self.masses[b] * self.xs[b];
        self.squares[square].mass_y += self.masses[b] * self.ys[b];
    }

    fn split(&mut self, square: usize) {
        let half = self.squares[square].size / 2;
        for k in 0..4 {
            let child =
                self.new_square(self.squares[square].x + half * (k % 2), self.squares[square].y + half * (k / 2), half);
            self.squares[square].children.push(child);
        }
        let old = self.squares[square].body.take().unwrap();
        let child = self.squares[square].children[self.quadrant(square, old)];
        self.squares[child].body = Some(old);
        self.add_mass(child, old);
        self.t.set("squares", self.squares.len());
    }

    fn visit(&mut self, square: usize) {
        let s = self.squares[square].clone();
        if s.mass == 0 || s.body == Some(self.target) {
            return; // an empty square pulls nothing, and the target not itself
        }
        let tx = self.xs[self.target];
        let ty = self.ys[self.target];
        if let Some(b) = s.body {
            self.pull(self.masses[b], (self.xs[b] - tx) as f64, (self.ys[b] - ty) as f64);
            self.plane.mark(b, "visited");
            self.trace_pull();
            return;
        }
        let cx = s.mass_x as f64 / s.mass as f64;
        let cy = s.mass_y as f64 / s.mass as f64;
        let dx = cx - tx as f64;
        let dy = cy - ty as f64;
        let d2 = dx * dx + dy * dy;
        let side = s.size as f64;
        // Far enough when side / distance < theta; squared, so no square root is needed. A square that holds the
        // target is always opened: its centre of mass includes the target itself.
        if !s.holds(tx, ty) && side * side < self.theta * self.theta * d2 {
            self.pull(s.mass, dx, dy);
            self.draw("group", square, "done");
            let mut inside = Vec::new();
            self.collect(square, &mut inside);
            self.plane.mark_all(&inside, "tree");
            let centre = self.plane.add_with(cx, cy, None, "diamond");
            self.plane.mark(centre, "done");
            self.trace_pull();
            return;
        }
        self.draw("opened", square, "frontier");
        for &child in &s.children {
            self.visit(child);
        }
    }

    fn pull(&mut self, mass: i64, dx: f64, dy: f64) {
        let d2 = dx * dx + dy * dy;
        self.ax += mass as f64 * dx / d2;
        self.ay += mass as f64 * dy / d2;
        self.interactions += 1;
    }

    fn trace_pull(&self) {
        let tx = self.xs[self.target] as f64;
        let ty = self.ys[self.target] as f64;
        let hx = tx + self.arrow * self.ax;
        let hy = ty + self.arrow * self.ay;
        self.plane.path("force", &[(tx, ty), (hx, hy)], false, "path");
        self.t.set("interactions", self.interactions);
    }

    /// The bodies in a square, untraced, in tree order.
    fn collect(&self, square: usize, out: &mut Vec<usize>) {
        let s = &self.squares[square];
        if let Some(b) = s.body {
            out.push(b);
        }
        for &child in &s.children {
            self.collect(child, out);
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let size = input["size"].as_i64();
    let mut plane = t.plane(
        "plane",
        &Json::object(vec![
            ("x_min", Json::from(0)),
            ("x_max", Json::from(size)),
            ("y_min", Json::from(0)),
            ("y_max", Json::from(size)),
        ]),
    );
    t.legend("active", "Target");
    t.legend("visited", "Pulls directly");
    t.legend("tree", "Pulls as a group");
    t.legend("frontier", "Opened");
    t.legend("done", "Centre of mass");
    let mut xs = Vec::new();
    let mut ys = Vec::new();
    let mut masses = Vec::new();
    for body in input["bodies"].as_array() {
        xs.push(body[0].as_i64());
        ys.push(body[1].as_i64());
        masses.push(body[2].as_i64());
    }
    let n = xs.len();
    let target = input["target"].as_usize();
    let theta = input["theta"].as_f64();
    t.set("theta", theta);
    let mut tree = BarnesHut::new(t, &mut plane, xs.clone(), ys.clone(), masses.clone(), size);
    for b in 0..n {
        // past 26 bodies the labels would crowd the picture
        let mut label = None;
        if n <= 26 {
            label = Some(format!("{} ({})", name(b), masses[b]));
        }
        tree.plane.add_with(xs[b], ys[b], label.as_deref(), "dot");
        tree.insert(b);
    }
    tree.plane.mark(target, "active");
    t.set("direct sum", n as i64 - 1);
    let arrow = input["arrow"].as_f64();
    let mut ex = 0.0;
    let mut ey = 0.0;
    for b in 0..n {
        // the exact sum over every other body, for comparison
        if b == target {
            continue;
        }
        let dx = (xs[b] - xs[target]) as f64;
        let dy = (ys[b] - ys[target]) as f64;
        let d2 = dx * dx + dy * dy;
        ex += masses[b] as f64 * dx / d2;
        ey += masses[b] as f64 * dy / d2;
    }
    let tx = xs[target] as f64;
    let ty = ys[target] as f64;
    let hx = tx + arrow * ex;
    let hy = ty + arrow * ey;
    tree.plane.path("exact", &[(tx, ty), (hx, hy)], false, "pivot");
    t.set("exact x", ex);
    t.set("exact y", ey);
    t.set("interactions", 0);
    let (ax, ay) = tree.force(target, theta, arrow);
    t.set("force x", ax);
    t.set("force y", ay);
}
