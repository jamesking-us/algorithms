//! Chan's algorithm: the convex hull in O(n log h) time, for h corners, by guessing h.
//!
//! Guess that the hull has at most m corners. Split the points into groups of m, find each group's
//! hull by Graham scan, and then wrap the whole set as Jarvis march does, but over the small hulls:
//! the next corner is the best of one tangent per small hull, and each tangent is found by binary
//! search. If m wrapping steps do not get back to the start, the guess was too small: square it.

use std::cmp::Ordering;

use algoviz::prelude::*;

type Positions = Vec<(f64, f64)>;

/// Point names: A, B, ..., Z, then A1, B1, ...
fn name(i: usize) -> String {
    let letter = ((b'A' + (i % 26) as u8) as char).to_string();
    if i < 26 { letter } else { format!("{letter}{}", i / 26) }
}

/// Twice the signed area of o, a, b: positive when o -> a -> b turns left, zero when they are in line.
fn cross(plane: &TracedPlane, o: usize, a: usize, b: usize) -> f64 {
    let ax = plane.x(a) - plane.x(o);
    let ay = plane.y(a) - plane.y(o);
    let bx = plane.x(b) - plane.x(o);
    let by = plane.y(b) - plane.y(o);
    ax * by - ay * bx
}

fn distance2(plane: &TracedPlane, a: usize, b: usize) -> f64 {
    let dx = plane.x(b) - plane.x(a);
    let dy = plane.y(b) - plane.y(a);
    dx * dx + dy * dy
}

/// The lowest point, the leftmost of those if several are equally low. It is always a corner.
fn lowest(plane: &TracedPlane, points: &[usize]) -> usize {
    let mut best = points[0];
    for &p in &points[1..] {
        if plane.y(p) < plane.y(best) || (plane.y(p) == plane.y(best) && plane.x(p) < plane.x(best)) {
            best = p;
        }
    }
    best
}

/// The corners of the hull of a few points, counter-clockwise from the lowest (see Graham scan).
fn graham_scan(plane: &TracedPlane, points: &[usize]) -> Vec<usize> {
    let pivot = lowest(plane, points);
    let by_angle = |a: usize, b: usize| {
        let turn = cross(plane, pivot, a, b);
        if turn != 0.0 {
            return turn > 0.0;
        }
        let near = distance2(plane, pivot, a);
        let far = distance2(plane, pivot, b);
        if near != far {
            return near < far;
        }
        a < b
    };
    let mut rest: Vec<usize> = points.iter().copied().filter(|&p| p != pivot).collect();
    rest.sort_by(|&a, &b| {
        if by_angle(a, b) {
            Ordering::Less
        } else if by_angle(b, a) {
            Ordering::Greater
        } else {
            Ordering::Equal
        }
    });
    let mut hull = vec![pivot];
    for p in rest {
        while hull.len() >= 2 && cross(plane, hull[hull.len() - 2], hull[hull.len() - 1], p) <= 0.0 {
            hull.pop();
        }
        hull.push(p);
    }
    hull
}

/// Seen from p, is a a better next corner than b? It is if b lies to its left, or in line but nearer.
fn better(plane: &TracedPlane, p: usize, a: usize, b: usize) -> bool {
    let turn = cross(plane, p, a, b);
    turn > 0.0 || (turn == 0.0 && distance2(plane, p, a) > distance2(plane, p, b))
}

/// The corner q of a small hull with the whole hull to the left of p -> q, by binary search.
///
/// Walking round the hull, the corners get better (seen from p) up to the tangent and then
/// worse: a single valley. Whether a step from corner i to i+1 goes downhill, together with
/// whether i beats corner 0, says on which side of the tangent i lies.
fn tangent(plane: &TracedPlane, hull: &[usize], p: usize) -> usize {
    let n = hull.len();
    if let Some(at) = hull.iter().position(|&h| h == p) {
        // p is a corner of this hull: the next corner round is the tangent
        return hull[(at + 1) % n];
    }
    let falls = |i: usize| better(plane, p, hull[(i + 1) % n], hull[i]);
    let starts_falling = falls(0);
    let mut lo = 1; // find the first corner from 1 on that is at or past the tangent; n stands for corner 0
    let mut hi = n;
    while lo < hi {
        let mid = (lo + hi) / 2;
        plane.pair(p, hull[mid]);
        let past = if starts_falling {
            !(falls(mid) && better(plane, p, hull[mid], hull[0]))
        } else {
            !falls(mid) && better(plane, p, hull[mid], hull[0])
        };
        if past {
            hi = mid;
        } else {
            lo = mid + 1;
        }
    }
    hull[lo % n]
}

fn positions(plane: &TracedPlane, points: &[usize]) -> Positions {
    points.iter().map(|&p| (plane.x(p), plane.y(p))).collect()
}

/// Return the corners of the convex hull, counter-clockwise from the lowest point.
fn chans_algorithm(plane: &TracedPlane, t: &Tracer, points: &[usize]) -> Vec<usize> {
    let n = points.len();
    let start = lowest(plane, points);
    let mut m: usize = 4;
    let mut attempt = 1;
    loop {
        m = m.min(n);
        t.set("attempt", attempt);
        t.set("m", m);
        // Split into groups of m points, in input order, and find the hull of each group.
        let groups: Vec<Vec<usize>> = points.chunks(m).map(|group| group.to_vec()).collect();
        let mut hulls = Vec::new();
        plane.mark_all(points, "idle");
        for (g, group) in groups.iter().enumerate() {
            for &p in group {
                plane.group(p, g);
            }
            let hull = graham_scan(plane, group);
            plane.path(&format!("group {g}"), &positions(plane, &hull), true, None);
            let inside: Vec<usize> = group.iter().copied().filter(|p| !hull.contains(p)).collect();
            if !inside.is_empty() {
                plane.mark_all(&inside, "rejected");
            }
            hulls.push(hull);
        }

        // Wrap: at most m steps, each taking the best of one tangent per small hull.
        let mut wrap = vec![start];
        plane.mark(start, "path");
        plane.path("wrap", &[(plane.x(start), plane.y(start))], false, "active");
        for _ in 0..m {
            let here = wrap[wrap.len() - 1];
            let mut candidates = Vec::new();
            for hull in &hulls {
                candidates.push(tangent(plane, hull, here));
            }
            let others: Vec<usize> = candidates.iter().copied().filter(|q| !wrap.contains(q)).collect();
            if !others.is_empty() {
                plane.mark_all(&others, "frontier");
            }
            let mut best = candidates[0];
            for &candidate in &candidates[1..] {
                if better(plane, here, candidate, best) {
                    best = candidate;
                }
            }
            if !others.is_empty() {
                plane.mark_all(&others, "idle");
            }
            if best == start {
                for g in 0..groups.len() {
                    plane.path(&format!("group {g}"), &[], false, None);
                }
                plane.path("wrap", &[], false, None);
                plane.path("hull", &positions(plane, &wrap), true, "done");
                t.set("corners", wrap.len());
                return wrap;
            }
            wrap.push(best);
            plane.mark(best, "path");
            plane.extend("wrap", plane.x(best), plane.y(best));
        }

        t.note(format!("{m} steps and the wrap is still open: the hull has more than {m} corners"));
        for g in 0..groups.len() {
            plane.path(&format!("group {g}"), &[], false, None);
        }
        m *= m;
        attempt += 1;
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("rejected", "Inside its group's hull");
    t.legend("frontier", "Tangent from a group");
    t.legend("path", "Corner found");
    t.legend("active", "Wrap so far");
    t.legend("done", "Convex hull");
    let mut plane = t.plane("plane", &input["plane"]);
    let mut points = Vec::new();
    for (i, point) in input["points"].as_array().iter().enumerate() {
        points.push(plane.add_with(point[0].as_f64(), point[1].as_f64(), name(i).as_str(), "dot"));
    }
    chans_algorithm(&plane, t, &points);
}
