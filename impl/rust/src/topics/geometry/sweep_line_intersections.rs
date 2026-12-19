//! Bentley-Ottmann: every crossing among line segments, found by sweeping a vertical line from left to right.
//!
//! Everything is exact. Endpoints are whole numbers, and a crossing's x is kept as a fraction
//! num / den, so events are ordered by cross-multiplying integers. Floating point is used only
//! to tell the plane where to draw.

use algoviz::prelude::*;

#[derive(Clone, Copy, PartialEq)]
enum Kind {
    Left,
    Crossing,
    Right,
}

type Segment = [i64; 4]; // x1, y1, x2, y2 with x1 < x2

/// Segment names: A, B, ..., Z, then A1, B1, ...
fn name(i: usize) -> String {
    let letter = ((b'A' + (i % 26) as u8) as char).to_string();
    if i < 26 { letter } else { format!("{letter}{}", i / 26) }
}

/// Positive when a -> b -> c turns left, negative when it turns right.
fn orient(ax: i64, ay: i64, bx: i64, by: i64, cx: i64, cy: i64) -> i64 {
    (bx - ax) * (cy - ay) - (by - ay) * (cx - ax)
}

/// Something happens where the sweep line reaches x = num / den (den > 0).
#[derive(Clone, Copy)]
struct Event {
    num: i64,
    den: i64,
    kind: Kind,
    a: usize,     // the segment; for a crossing, the one that is lower just before it
    b: usize,     // for a crossing, the one that is higher just before it
    point: usize, // the point in the plane that marks it
}

/// Segments in general position: none vertical, no shared endpoints, no endpoint on another
/// segment, no three through one point, and no two events at the same x.
struct Sweep<'a> {
    t: &'a Tracer,
    plane: &'a mut TracedPlane,
    seg: Vec<Segment>,
    status: Vec<usize>,    // the segments the sweep line cuts, from bottom to top
    events: Vec<Event>,    // in increasing x: the sweep takes the first
    known: Vec<Vec<bool>>, // crossings already scheduled
    tested: i64,
    crossings: Vec<(usize, usize)>,
}

impl<'a> Sweep<'a> {
    fn new(t: &'a Tracer, plane: &'a mut TracedPlane, segments: Vec<Segment>) -> Sweep<'a> {
        let n = segments.len();
        Sweep {
            t,
            plane,
            seg: segments,
            status: Vec::new(),
            events: Vec::new(),
            known: vec![vec![false; n]; n],
            tested: 0,
            crossings: Vec::new(),
        }
    }

    fn run(&mut self, left_points: &[usize], right_points: &[usize]) -> Vec<(usize, usize)> {
        for s in 0..self.seg.len() {
            self.schedule(Event { num: self.seg[s][0], den: 1, kind: Kind::Left, a: s, b: 0, point: left_points[s] });
            self.schedule(Event { num: self.seg[s][2], den: 1, kind: Kind::Right, a: s, b: 0, point: right_points[s] });
        }
        while !self.events.is_empty() {
            let event = self.events.remove(0);
            let x = event.num as f64 / event.den as f64;
            self.plane.path("sweep", &[(x, self.plane.y_min()), (x, self.plane.y_max())], false, "pivot");
            if event.kind == Kind::Left {
                self.arrive(&event);
            } else if event.kind == Kind::Right {
                self.leave(&event);
            } else {
                self.cross(&event);
            }
        }
        self.plane.path("sweep", &[], false, None);
        self.crossings.clone()
    }

    fn draw(&self, s: usize, state: Option<&str>) {
        let g = &self.seg[s];
        self.plane.path(&name(s), &[(g[0] as f64, g[1] as f64), (g[2] as f64, g[3] as f64)], false, state);
    }

    /// Is segment s below segment u where the sweep line is, at x = num / den?
    fn lower(&self, s: usize, u: usize, num: i64, den: i64) -> bool {
        // On segment s, y = y1 + (x - x1) * dy / dx = (y1 * dx * den + (num - x1 * den) * dy) / (dx * den).
        let [sx1, sy1, sx2, sy2] = self.seg[s];
        let s_num = sy1 * (sx2 - sx1) * den + (num - sx1 * den) * (sy2 - sy1);
        let s_den = (sx2 - sx1) * den;
        let [ux1, uy1, ux2, uy2] = self.seg[u];
        let u_num = uy1 * (ux2 - ux1) * den + (num - ux1 * den) * (uy2 - uy1);
        let u_den = (ux2 - ux1) * den;
        s_num * u_den < u_num * s_den
    }

    /// Put an event into the queue, keeping it ordered by x.
    fn schedule(&mut self, event: Event) {
        let mut i = self.events.len();
        while i > 0 && event.num * self.events[i - 1].den < self.events[i - 1].num * event.den {
            i -= 1;
        }
        self.events.insert(i, event);
    }

    /// A segment starts: put it in its place in the status and test it against its two new neighbours.
    fn arrive(&mut self, event: &Event) {
        let s = event.a;
        self.plane.mark(event.point, "visited");
        let mut i = 0;
        while i < self.status.len() && self.lower(self.status[i], s, event.num, event.den) {
            i += 1;
        }
        self.status.insert(i, s);
        self.draw(s, Some("active"));
        self.show_status();
        if i > 0 {
            self.test(self.status[i - 1], s, event);
        }
        if i + 1 < self.status.len() {
            self.test(s, self.status[i + 1], event);
        }
    }

    /// A segment ends: its two neighbours become neighbours of each other, so test them.
    fn leave(&mut self, event: &Event) {
        let s = event.a;
        self.plane.mark(event.point, "visited");
        let i = self.status.iter().position(|&x| x == s).unwrap();
        self.status.remove(i);
        self.draw(s, Some("done"));
        self.show_status();
        if 0 < i && i < self.status.len() {
            self.test(self.status[i - 1], self.status[i], event);
        }
    }

    /// Two neighbours cross: report it, swap them, and test each against its new neighbour.
    fn cross(&mut self, event: &Event) {
        let a = event.a;
        let b = event.b;
        self.plane.mark(event.point, "path");
        self.crossings.push((a, b));
        self.t.set("crossings", self.crossings.len());
        let i = self.status.iter().position(|&x| x == a).unwrap();
        self.status[i] = b;
        self.status[i + 1] = a;
        self.show_status();
        if i > 0 {
            self.test(self.status[i - 1], b, event);
        }
        if i + 2 < self.status.len() {
            self.test(a, self.status[i + 2], event);
        }
    }

    /// Segments s (below) and u (above) have just become neighbours. Do they cross ahead of the sweep?
    fn test(&mut self, s: usize, u: usize, now: &Event) {
        self.tested += 1;
        self.t.set("pairs tested", self.tested);
        self.draw(s, Some("frontier"));
        self.draw(u, Some("frontier"));
        let [ax, ay, bx, by] = self.seg[s];
        let [cx, cy, dx, dy] = self.seg[u];
        // They cross when each segment's ends lie on opposite sides of the other one.
        let crossing = ((orient(ax, ay, bx, by, cx, cy) > 0) != (orient(ax, ay, bx, by, dx, dy) > 0))
            && ((orient(cx, cy, dx, dy, ax, ay) > 0) != (orient(cx, cy, dx, dy, bx, by) > 0));
        if crossing && !self.known[s][u] {
            // The crossing is at (ax, ay) + t (bx - ax, by - ay) with t = cross(c - a, d - c) / cross(b - a, d - c).
            let mut den = (bx - ax) * (dy - cy) - (by - ay) * (dx - cx);
            let t_num = (cx - ax) * (dy - cy) - (cy - ay) * (dx - cx);
            let mut x_num = ax * den + (bx - ax) * t_num;
            let mut y_num = ay * den + (by - ay) * t_num;
            if den < 0 {
                den = -den;
                x_num = -x_num;
                y_num = -y_num;
            }
            // Only a crossing to the right of the sweep line is news: those to the left are done.
            if x_num * now.den > now.num * den {
                self.known[s][u] = true;
                self.known[u][s] = true;
                let point = self.plane.add_with(x_num as f64 / den as f64, y_num as f64 / den as f64, None, "diamond");
                self.plane.mark(point, "frontier");
                self.schedule(Event { num: x_num, den, kind: Kind::Crossing, a: s, b: u, point });
            }
        }
        self.draw(s, Some("active"));
        self.draw(u, Some("active"));
    }

    fn show_status(&self) {
        let mut text = String::new();
        for &s in &self.status {
            if !text.is_empty() {
                text += ", ";
            }
            text += &name(s);
        }
        self.t.set("status", if text.is_empty() { "empty".to_string() } else { text });
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("plane", &input["plane"]);
    let mut segments: Vec<Segment> = Vec::new();
    for g in input["segments"].as_array() {
        let s = [g[0].as_i64(), g[1].as_i64(), g[2].as_i64(), g[3].as_i64()];
        segments.push(if s[0] < s[2] { s } else { [s[2], s[3], s[0], s[1]] });
    }
    let mut left_points = Vec::new();
    let mut right_points = Vec::new();
    for (s, g) in segments.iter().enumerate() {
        left_points.push(plane.add_with(g[0] as f64, g[1] as f64, name(s).as_str(), "dot"));
        right_points.push(plane.add(g[2] as f64, g[3] as f64));
    }
    let count = segments.len();
    let mut sweep = Sweep::new(t, &mut plane, segments);
    for s in 0..count {
        sweep.draw(s, None);
    }
    t.set("brute force", count * count.saturating_sub(1) / 2);
    t.set("pairs tested", 0);
    t.set("crossings", 0);
    sweep.run(&left_points, &right_points);
}
