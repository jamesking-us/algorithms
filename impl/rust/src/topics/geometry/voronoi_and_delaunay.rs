//! Delaunay triangulation by Bowyer-Watson, then the Voronoi diagram as its dual.
//!
//! The tests that decide anything are exact: coordinates are whole numbers and the in-circle
//! test is an integer determinant. Circumcentres are fractions, and are turned into floating
//! point only to be drawn.

use std::collections::BTreeSet;

use algoviz::prelude::*;

/// A triangle far larger than the picture that holds every point (0..60): its corners lie
/// far outside the plane, so the edges that reach them leave the picture.
const SUPER: [[i64; 2]; 3] = [[-9973, -10007], [10039, -9967], [31, 10009]];
const STEPS: usize = 48; // corners of the polygon drawn for a circle
const TURN: f64 = std::f64::consts::TAU / STEPS as f64;

type Triangle = [usize; 3];
type Point = (f64, f64);

/// Point names: A, B, ..., Z, then A1, B1, ...
fn name(i: usize) -> String {
    let letter = ((b'A' + (i % 26) as u8) as char).to_string();
    if i < 26 { letter } else { format!("{letter}{}", i / 26) }
}

/// Positive when d is inside the circle through a, b, c (counter-clockwise), negative outside.
/// The 3-by-3 determinant of the rows (x - dx, y - dy, (x - dx)^2 + (y - dy)^2).
fn in_circle(a: (i64, i64), b: (i64, i64), c: (i64, i64), d: (i64, i64)) -> i64 {
    let adx = a.0 - d.0;
    let ady = a.1 - d.1;
    let bdx = b.0 - d.0;
    let bdy = b.1 - d.1;
    let cdx = c.0 - d.0;
    let cdy = c.1 - d.1;
    let ad = adx * adx + ady * ady;
    let bd = bdx * bdx + bdy * bdy;
    let cd = cdx * cdx + cdy * cdy;
    adx * (bdy * cd - cdy * bd) - ady * (bdx * cd - cdx * bd) + ad * (bdx * cdy - cdx * bdy)
}

/// The centre of the circle through a, b and c: two exact fractions, one division each.
fn circumcentre((ax, ay): (i64, i64), (bx, by): (i64, i64), (cx, cy): (i64, i64)) -> Point {
    let d = 2 * (ax * (by - cy) + bx * (cy - ay) + cx * (ay - by));
    let a2 = ax * ax + ay * ay;
    let b2 = bx * bx + by * by;
    let c2 = cx * cx + cy * cy;
    let ux = a2 * (by - cy) + b2 * (cy - ay) + c2 * (ay - by);
    let uy = a2 * (cx - bx) + b2 * (ax - cx) + c2 * (bx - ax);
    (ux as f64 / d as f64, uy as f64 / d as f64)
}

/// A circle around (cx, cy) through (px, py), as a polygon: no square root is needed.
fn circle(cx: f64, cy: f64, px: f64, py: f64) -> Vec<Point> {
    let dx = px - cx;
    let dy = py - cy;
    let mut corners = Vec::new();
    for k in 0..STEPS {
        let c = fmath::cos(k as f64 * TURN);
        let s = fmath::sin(k as f64 * TURN);
        corners.push((cx + (dx * c - dy * s), cy + (dx * s + dy * c)));
    }
    corners
}

/// Does the triangle have the directed edge u -> v?
fn has_edge(triangle: &Triangle, u: usize, v: usize) -> bool {
    for k in 0..3 {
        if triangle[k] == u && triangle[(k + 1) % 3] == v {
            return true;
        }
    }
    false
}

/// Triangles are vertex numbers in counter-clockwise order. Vertices 0 .. n-1 are the points;
/// n, n+1 and n+2 are the corners of the super-triangle.
struct Delaunay<'a> {
    t: &'a Tracer,
    plane: &'a mut TracedPlane,
    n: usize,
    xs: Vec<i64>,
    ys: Vec<i64>,
    triangles: Vec<Triangle>,
    drawn: BTreeSet<(usize, usize)>, // the edges on screen
    fan: Vec<(usize, usize)>,        // the edges made by the last insertion
    tests: i64,
}

impl<'a> Delaunay<'a> {
    fn new(t: &'a Tracer, plane: &'a mut TracedPlane, mut xs: Vec<i64>, mut ys: Vec<i64>) -> Delaunay<'a> {
        let n = xs.len();
        for corner in SUPER {
            xs.push(corner[0]);
            ys.push(corner[1]);
        }
        Delaunay { t, plane, n, xs, ys, triangles: Vec::new(), drawn: BTreeSet::new(), fan: Vec::new(), tests: 0 }
    }

    fn triangulate(&mut self) {
        self.triangles.push([self.n, self.n + 1, self.n + 2]);
        self.t.note("Start with one huge triangle around every point; its corners are far outside the picture");
        for p in 0..self.n {
            self.insert(p);
        }
        self.remove_super();
    }

    /// Each triangle's circumcentre is a Voronoi vertex. Join the centres of triangles that
    /// share an edge; an edge on the hull gets a ray outwards instead.
    fn voronoi(&mut self) {
        self.t.note("The Voronoi diagram: join the circumcentres of every two triangles that share an edge");
        let mut centres = Vec::new();
        for tri in &self.triangles {
            let centre = circumcentre(self.at(tri[0]), self.at(tri[1]), self.at(tri[2]));
            centres.push(centre);
            let (x, y) = centre;
            if self.plane.x_min() <= x && x <= self.plane.x_max() && self.plane.y_min() <= y && y <= self.plane.y_max()
            {
                self.plane.add_with(x, y, None, "diamond");
            }
        }
        let mut rays = 0;
        let count = self.triangles.len();
        for i in 0..count {
            let triangle = self.triangles[i];
            for k in 0..3 {
                let u = triangle[k];
                let v = triangle[(k + 1) % 3];
                let mut neighbour = None;
                for j in 0..count {
                    if has_edge(&self.triangles[j], v, u) {
                        neighbour = Some(j);
                    }
                }
                let from = centres[i];
                match neighbour {
                    Some(j) if j > i => {
                        self.plane.path(&format!("voronoi {i} {j}"), &[from, centres[j]], false, "path");
                    }
                    Some(_) => {}
                    None => {
                        // A hull edge: the cell boundary runs out to the right of u -> v, for ever.
                        let out_x = from.0 + 100.0 * (self.y(v) - self.y(u)) as f64;
                        let out_y = from.1 - 100.0 * (self.x(v) - self.x(u)) as f64;
                        self.plane.path(&format!("ray {rays}"), &[from, (out_x, out_y)], false, "path");
                        rays += 1;
                    }
                }
            }
        }
    }

    fn x(&self, v: usize) -> i64 {
        self.xs[v]
    }
    fn y(&self, v: usize) -> i64 {
        self.ys[v]
    }
    fn at(&self, v: usize) -> (i64, i64) {
        (self.xs[v], self.ys[v])
    }
    fn is_super(&self, v: usize) -> bool {
        v >= self.n
    }
    fn uses_super(&self, tri: &Triangle) -> bool {
        self.is_super(tri[0]) || self.is_super(tri[1]) || self.is_super(tri[2])
    }

    fn draw_edge(&mut self, u: usize, v: usize, state: Option<&str>) {
        let a = u.min(v);
        let b = u.max(v);
        if self.is_super(a) {
            return; // both ends are far outside the picture
        }
        self.drawn.insert((a, b));
        self.plane.path(
            &format!("edge {a} {b}"),
            &[(self.x(a) as f64, self.y(a) as f64), (self.x(b) as f64, self.y(b) as f64)],
            false,
            state,
        );
    }

    fn erase_edge(&mut self, u: usize, v: usize) {
        let a = u.min(v);
        let b = u.max(v);
        if self.drawn.remove(&(a, b)) {
            self.plane.path(&format!("edge {a} {b}"), &[], false, None);
        }
    }

    /// Is point p strictly inside the circle through the triangle's corners?
    fn contains(&self, tri: &Triangle, p: usize) -> bool {
        in_circle(self.at(tri[0]), self.at(tri[1]), self.at(tri[2]), self.at(p)) > 0
    }

    /// Remove every triangle whose circle holds p, then join p to the edge of the hole.
    fn insert(&mut self, p: usize) {
        for (u, v) in std::mem::take(&mut self.fan) {
            self.draw_edge(u, v, None);
        }
        self.plane.mark(p, "active");

        let mut bad = Vec::new();
        let mut kept = Vec::new();
        for triangle in &self.triangles {
            self.tests += 1;
            if self.contains(triangle, p) {
                bad.push(*triangle);
            } else {
                kept.push(*triangle);
            }
        }
        self.t.set("in-circle tests", self.tests);
        self.t.set("cavity triangles", bad.len());
        let mut circles = 0;
        for tri in &bad {
            if !self.uses_super(tri) {
                let (centre_x, centre_y) = circumcentre(self.at(tri[0]), self.at(tri[1]), self.at(tri[2]));
                self.plane.path(
                    &format!("circle {circles}"),
                    &circle(centre_x, centre_y, self.x(tri[0]) as f64, self.y(tri[0]) as f64),
                    true,
                    "rejected",
                );
                circles += 1;
            }
        }

        // The hole's edge: edges of bad triangles that no other bad triangle shares. A shared
        // edge is inside the hole, and goes.
        let mut boundary = Vec::new();
        for i in 0..bad.len() {
            for k in 0..3 {
                let u = bad[i][k];
                let v = bad[i][(k + 1) % 3];
                let mut shared = false;
                for j in 0..bad.len() {
                    if j != i && has_edge(&bad[j], v, u) {
                        shared = true;
                    }
                }
                if !shared {
                    boundary.push((u, v));
                } else if u < v {
                    self.erase_edge(u, v);
                }
            }
        }
        self.triangles = kept;
        for (u, v) in boundary {
            self.triangles.push([u, v, p]);
            self.draw_edge(p, u, Some("active"));
            self.fan.push((p, u));
        }
        for k in 0..circles {
            self.plane.path(&format!("circle {k}"), &[], false, None);
        }
        self.plane.mark(p, "visited");
        self.t.set("triangles", self.triangles.len());
    }

    /// Drop every triangle that uses a corner of the super-triangle: what is left is the triangulation.
    fn remove_super(&mut self) {
        for (u, v) in std::mem::take(&mut self.fan) {
            self.draw_edge(u, v, None);
        }
        self.t.note("Drop every triangle that uses a corner of the huge triangle");
        let mut kept = Vec::new();
        for triangle in self.triangles.clone() {
            if self.uses_super(&triangle) {
                for k in 0..3 {
                    let u = triangle[k];
                    let v = triangle[(k + 1) % 3];
                    if self.is_super(u) || self.is_super(v) {
                        self.erase_edge(u, v); // an edge between two points stays: it is on the hull
                    }
                }
            } else {
                kept.push(triangle);
            }
        }
        self.triangles = kept;
        self.t.set("triangles", self.triangles.len());
        let points: Vec<usize> = (0..self.n).collect();
        self.plane.mark_all(&points, "done");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("plane", &input["plane"]);
    let mut xs = Vec::new();
    let mut ys = Vec::new();
    for p in input["points"].as_array() {
        xs.push(p[0].as_i64());
        ys.push(p[1].as_i64());
    }
    for i in 0..xs.len() {
        plane.add_with(xs[i] as f64, ys[i] as f64, name(i).as_str(), "dot");
    }
    let mut delaunay = Delaunay::new(t, &mut plane, xs, ys);
    delaunay.triangulate();
    delaunay.voronoi();
}
