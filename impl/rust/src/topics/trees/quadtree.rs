//! A point-region (bucket) quadtree: squares that split into four when they hold too many points, and a range search that skips squares.

use algoviz::prelude::*;

type Box2 = [i64; 4]; // x_lo, y_lo, x_hi, y_hi

/// Point names: A, B, ..., Z, then A1, B1, ...
fn name(i: usize) -> String {
    let letter = ((b'A' + (i % 26) as u8) as char).to_string();
    if i < 26 { letter } else { format!("{letter}{}", i / 26) }
}

/// A position in the plane.
fn at(x: i64, y: i64) -> (f64, f64) {
    (x as f64, y as f64)
}

/// A square of the plane: x <= px < x + size and y <= py < y + size. A leaf holds up to
/// `capacity` points. A square that has split holds none itself: its four children, south-west,
/// south-east, north-west and north-east, cover it exactly. Squares refer to each other by number.
struct Square {
    x: i64,
    y: i64,
    size: i64,
    depth: i64,
    points: Vec<usize>,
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
}

struct Quadtree {
    t: Tracer,
    plane: TracedPlane,
    xs: Vec<i64>,
    ys: Vec<i64>,
    capacity: usize,
    squares: Vec<Square>,
    deepest: i64,
    looked: i64,
}

impl Quadtree {
    fn new(t: &Tracer, plane: TracedPlane, xs: Vec<i64>, ys: Vec<i64>, size: i64, capacity: usize) -> Quadtree {
        let mut tree = Quadtree { t: t.clone(), plane, xs, ys, capacity, squares: Vec::new(), deepest: 0, looked: 0 };
        tree.new_square(0, 0, size, 0);
        tree
    }

    /// Walk down to the leaf whose square holds the point; split it while it is full.
    fn insert(&mut self, p: usize) {
        let mut square = 0;
        while !self.squares[square].children.is_empty() {
            square = self.squares[square].children[self.quadrant(square, p)];
        }
        self.draw(square, "active");
        while self.squares[square].points.len() == self.capacity {
            self.split(square);
            self.draw(square, None);
            square = self.squares[square].children[self.quadrant(square, p)];
            self.draw(square, "active");
        }
        self.squares[square].points.push(p);
        self.plane.mark(p, "done");
        self.draw(square, None);
    }

    /// Every point inside the rectangle x_lo, y_lo, x_hi, y_hi, edges included.
    fn search(&mut self, bounds: &Box2) -> Vec<usize> {
        let mut found = Vec::new();
        self.looked = 0;
        self.search_in(0, bounds, &mut found);
        found
    }

    fn new_square(&mut self, x: i64, y: i64, size: i64, depth: i64) -> usize {
        self.squares.push(Square { x, y, size, depth, points: Vec::new(), children: Vec::new() });
        let number = self.squares.len() - 1;
        self.draw(number, None);
        number
    }

    fn draw<'a>(&self, square: usize, state: impl Into<Option<&'a str>>) {
        self.plane.path(&format!("square {square}"), &self.squares[square].corners(), true, state);
    }

    /// Which child holds the point: 0 south-west, 1 south-east, 2 north-west, 3 north-east.
    fn quadrant(&self, square: usize, p: usize) -> usize {
        let s = &self.squares[square];
        let half = s.size / 2;
        let east = if self.xs[p] >= s.x + half { 1 } else { 0 };
        let north = if self.ys[p] >= s.y + half { 2 } else { 0 };
        east + north
    }

    /// Give a full square four children and hand its points down to them.
    fn split(&mut self, square: usize) {
        let half = self.squares[square].size / 2;
        self.t.note(format!(
            "The square at ({}, {}) is full: split it into four of side {half}",
            self.squares[square].x, self.squares[square].y
        ));
        for k in 0..4 {
            let x = self.squares[square].x + half * (k % 2);
            let y = self.squares[square].y + half * (k / 2);
            let child = self.new_square(x, y, half, self.squares[square].depth + 1);
            self.squares[square].children.push(child);
        }
        let points = std::mem::take(&mut self.squares[square].points);
        for q in points {
            let child = self.squares[square].children[self.quadrant(square, q)];
            self.squares[child].points.push(q);
        }
        self.deepest = self.deepest.max(self.squares[square].depth + 1);
        self.t.set("squares", self.squares.len());
        self.t.set("depth", self.deepest);
    }

    fn search_in(&mut self, square: usize, bounds: &Box2, found: &mut Vec<usize>) {
        let [x_lo, y_lo, x_hi, y_hi] = *bounds;
        let s = &self.squares[square];
        let overlaps = s.x <= x_hi && x_lo < s.x + s.size && s.y <= y_hi && y_lo < s.y + s.size;
        if !overlaps {
            // Nothing in this square can be in the rectangle: skip it and everything under it.
            self.draw(square, "rejected");
            let mut skipped = Vec::new();
            self.collect(square, &mut skipped);
            if !skipped.is_empty() {
                self.plane.mark_all(&skipped, "rejected");
            }
            return;
        }
        self.draw(square, "active");
        let points = self.squares[square].points.clone();
        for p in points {
            self.looked += 1;
            self.t.set("points tested", self.looked);
            if x_lo <= self.xs[p] && self.xs[p] <= x_hi && y_lo <= self.ys[p] && self.ys[p] <= y_hi {
                found.push(p);
                self.plane.mark(p, "path");
                self.t.set("found", found.len());
            } else {
                self.plane.mark(p, "visited");
            }
        }
        let children = self.squares[square].children.clone();
        for child in children {
            self.search_in(child, bounds, found);
        }
    }

    /// The points in a square, untraced.
    fn collect(&self, square: usize, out: &mut Vec<usize>) {
        let s = &self.squares[square];
        out.extend_from_slice(&s.points);
        for &child in &s.children {
            self.collect(child, out);
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let size = input["size"].as_i64();
    let plane = t.plane(
        "plane",
        &Json::object(vec![
            ("x_min", Json::from(0)),
            ("x_max", Json::from(size)),
            ("y_min", Json::from(0)),
            ("y_max", Json::from(size)),
        ]),
    );
    let mut xs = Vec::new();
    let mut ys = Vec::new();
    for point in input["points"].as_array() {
        xs.push(point[0].as_i64());
        ys.push(point[1].as_i64());
    }
    let capacity = input["capacity"].as_usize();
    t.set("capacity", capacity);
    let mut tree = Quadtree::new(t, plane, xs.clone(), ys.clone(), size, capacity);
    let mut points = Vec::new();
    for i in 0..xs.len() {
        let p = tree.plane.add_with(xs[i], ys[i], name(i).as_str(), "dot");
        points.push(p);
        tree.insert(p);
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
