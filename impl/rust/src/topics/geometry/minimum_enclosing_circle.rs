//! Welzl's algorithm: the smallest circle around a set of points, in expected linear time.
//!
//! The points are shuffled, then added one at a time. A point outside the circle so far must lie on
//! the new circle, which is found by the same method with that point held on the boundary. Every
//! decision is exact: coordinates are whole numbers, and "inside the circle" is the sign of an
//! integer determinant. The centre and radius are fractions, turned into floating point only to be
//! drawn.

use algoviz::prelude::*;

const STEPS: usize = 48; // corners of the polygon drawn for a circle
const TURN: f64 = std::f64::consts::TAU / STEPS as f64;

type Point = (f64, f64);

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

/// The circle is kept as the one, two or three points that lie on it. One point: a circle of
/// radius zero. Two: the circle with them at the ends of a diameter. Three: the circle through
/// all of them.
struct Welzl<'a> {
    plane: &'a TracedPlane,
    t: &'a Tracer,
    xs: Vec<i64>,
    ys: Vec<i64>,
    boundary: Vec<usize>,
    shown: bool, // is a circle on screen?
}

impl<'a> Welzl<'a> {
    fn new(plane: &'a TracedPlane, t: &'a Tracer, xs: Vec<i64>, ys: Vec<i64>) -> Welzl<'a> {
        Welzl { plane, t, xs, ys, boundary: Vec::new(), shown: false }
    }

    /// Return the one, two or three of the points 0 .. n-1 that lie on their smallest circle.
    fn solve(&mut self, n: usize) -> Vec<usize> {
        let plane = self.plane;
        self.boundary = vec![0];
        self.draw("active");
        plane.mark(0, "visited");
        for i in 1..n {
            if !self.test(i) {
                // i is outside the smallest circle of the points before it, so it lies on the
                // smallest circle of them all. Start again with i held on the boundary.
                plane.mark(i, "pivot");
                self.boundary = vec![i];
                self.draw("active");
                for j in 0..i {
                    if !self.test(j) {
                        // Now i and j are both on the boundary.
                        plane.mark(j, "pivot");
                        self.boundary = vec![i, j];
                        self.draw("active");
                        for k in 0..j {
                            if !self.test(k) {
                                // Three points fix the circle.
                                self.boundary = vec![i, j, k];
                                self.draw("active");
                            }
                        }
                        plane.mark(j, "visited");
                    }
                }
            }
            plane.mark(i, "visited");
        }
        self.draw("done");
        self.boundary.clone()
    }

    /// The squared distance between two points.
    fn distance2(&self, a: usize, b: usize) -> i64 {
        let dx = self.x(b) - self.x(a);
        let dy = self.y(b) - self.y(a);
        dx * dx + dy * dy
    }

    /// Positive when a, b, c run counter-clockwise, negative when clockwise.
    fn orientation(&self, a: usize, b: usize, c: usize) -> i64 {
        (self.x(b) - self.x(a)) * (self.y(c) - self.y(a)) - (self.y(b) - self.y(a)) * (self.x(c) - self.x(a))
    }

    /// Positive when d is inside the circle through a, b, c (counter-clockwise), negative outside.
    /// The 3-by-3 determinant of the rows (x - dx, y - dy, (x - dx)^2 + (y - dy)^2).
    fn in_circle(&self, a: usize, b: usize, c: usize, d: usize) -> i64 {
        let adx = self.x(a) - self.x(d);
        let ady = self.y(a) - self.y(d);
        let bdx = self.x(b) - self.x(d);
        let bdy = self.y(b) - self.y(d);
        let cdx = self.x(c) - self.x(d);
        let cdy = self.y(c) - self.y(d);
        let ad = adx * adx + ady * ady;
        let bd = bdx * bdx + bdy * bdy;
        let cd = cdx * cdx + cdy * cdy;
        adx * (bdy * cd - cdy * bd) - ady * (bdx * cd - cdx * bd) + ad * (bdx * cdy - cdx * bdy)
    }

    /// Is p inside the circle, or on it?
    fn contains(&self, p: usize) -> bool {
        if self.boundary.len() == 1 {
            let a = self.boundary[0];
            return self.x(p) == self.x(a) && self.y(p) == self.y(a);
        }
        if self.boundary.len() == 2 {
            // Inside the circle on the diameter ab exactly when a and b are seen at a right angle or more.
            let a = self.boundary[0];
            let b = self.boundary[1];
            return (self.x(p) - self.x(a)) * (self.x(p) - self.x(b))
                + (self.y(p) - self.y(a)) * (self.y(p) - self.y(b))
                <= 0;
        }
        let a = self.boundary[0];
        let b = self.boundary[1];
        let c = self.boundary[2];
        let side = self.in_circle(a, b, c, p);
        if self.orientation(a, b, c) > 0 { side >= 0 } else { side <= 0 }
    }

    /// Test one point, and show the answer.
    fn test(&self, p: usize) -> bool {
        self.plane.probe(p);
        let inside = self.contains(p);
        self.t.set("test", format!("{}{}", p + 1, if inside { " is inside" } else { " is outside" }));
        inside
    }

    /// Show the circle through the boundary points, and its squared radius.
    fn draw(&mut self, state: &str) {
        let a = self.boundary[0];
        if self.boundary.len() == 1 {
            if self.shown {
                self.plane.path("circle", &[], false, None); // it shrinks to the single point
                self.shown = false;
            }
            self.t.set("radius²", 0);
            return;
        }
        let cx;
        let cy;
        let radius2;
        if self.boundary.len() == 2 {
            let b = self.boundary[1];
            cx = (self.x(a) + self.x(b)) as f64 / 2.0;
            cy = (self.y(a) + self.y(b)) as f64 / 2.0;
            radius2 = self.distance2(a, b) as f64 / 4.0;
        } else {
            let b = self.boundary[1];
            let c = self.boundary[2];
            let (x, y) = (|p: usize| self.x(p), |p: usize| self.y(p));
            // The circumcentre: two exact fractions, one division each.
            let d = 2 * (x(a) * (y(b) - y(c)) + x(b) * (y(c) - y(a)) + x(c) * (y(a) - y(b)));
            let a2 = x(a) * x(a) + y(a) * y(a);
            let b2 = x(b) * x(b) + y(b) * y(b);
            let c2 = x(c) * x(c) + y(c) * y(c);
            let ux = a2 * (y(b) - y(c)) + b2 * (y(c) - y(a)) + c2 * (y(a) - y(b));
            let uy = a2 * (x(c) - x(b)) + b2 * (x(a) - x(c)) + c2 * (x(b) - x(a));
            cx = ux as f64 / d as f64;
            cy = uy as f64 / d as f64;
            // The radius is |ab| |bc| |ca| / d, so its square is one exact fraction too.
            let product = self.distance2(a, b) * self.distance2(b, c) * self.distance2(c, a);
            radius2 = product as f64 / (d * d) as f64;
        }
        self.plane.path("circle", &circle(cx, cy, self.x(a) as f64, self.y(a) as f64), true, state);
        self.shown = true;
        self.t.set("radius²", radius2);
    }

    fn x(&self, p: usize) -> i64 {
        self.xs[p]
    }
    fn y(&self, p: usize) -> i64 {
        self.ys[p]
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("pivot", "Held on the circle");
    t.legend("visited", "Added");
    // Shuffle first, then number the points in the order they will be added.
    let points = input["points"].as_array();
    let mut order: Vec<usize> = (0..points.len()).collect();
    let mut prng = Prng::new(input["seed"].as_u64());
    prng.shuffle(&mut order);
    let mut plane = t.plane("plane", &input["plane"]);
    let mut xs = Vec::new();
    let mut ys = Vec::new();
    for (k, &index) in order.iter().enumerate() {
        let point = &points[index];
        xs.push(point[0].as_i64());
        ys.push(point[1].as_i64());
        plane.add_with(point[0].as_i64() as f64, point[1].as_i64() as f64, (k + 1).to_string().as_str(), "dot");
    }
    t.note("The points are shuffled, and numbered in the order they are added");
    let n = xs.len();
    let mut search = Welzl::new(&plane, t, xs, ys);
    let boundary = search.solve(n);
    plane.mark_all(&boundary, "path");
}
