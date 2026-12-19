//! Collision detection between two convex polygons: a quick test on their bounding boxes, then the separating
//! axis theorem (SAT) and the Gilbert-Johnson-Keerthi algorithm (GJK).
//!
//! Two convex shapes are apart exactly when some line separates them, and then one such line is parallel to an
//! edge of one of them. SAT projects both polygons onto the normal of every edge: a gap on any axis proves they
//! are apart, and if every axis overlaps, the smallest overlap gives the shortest push that separates them.
//! GJK asks the same question of the Minkowski difference A - B, the set of all a - b: the shapes meet exactly
//! when it contains the origin. It builds a triangle of points of A - B, each found by a support query (the
//! point furthest in a direction), always heading towards the origin, until the triangle holds the origin or
//! a support point fails to get past it.

use algoviz::prelude::*;

type Point = (f64, f64);
type Polygon = Vec<Point>;

const MAX_STEPS: i64 = 32; // GJK never needs this many steps on the shapes here; it only guards against looping

/// Newton's method from above: each step lands nearer the root, until it stops getting smaller.
fn square_root(x: f64) -> f64 {
    if x <= 0.0 {
        return 0.0;
    }
    let mut r = if x > 1.0 { x } else { 1.0 };
    loop {
        let next = 0.5 * (r + x / r);
        if next >= r {
            return r;
        }
        r = next;
    }
}

fn dot(a: Point, b: Point) -> f64 {
    a.0 * b.0 + a.1 * b.1
}

fn cross(a: Point, b: Point) -> f64 {
    a.0 * b.1 - a.1 * b.0
}

/// The number to two decimal places, written the same way in every language.
fn decimal(value: f64) -> String {
    let hundredths = (value.abs() * 100.0 + 0.5) as i64;
    let text = format!("{}.{}{}", hundredths / 100, hundredths % 100 / 10, hundredths % 10);
    if value < 0.0 && hundredths > 0 { format!("-{text}") } else { text }
}

struct Box2 {
    x0: f64,
    y0: f64,
    x1: f64,
    y1: f64,
}

/// The axis-aligned bounding box: least x, least y, greatest x, greatest y.
fn bounding_box(poly: &Polygon) -> Box2 {
    let mut out = Box2 { x0: poly[0].0, y0: poly[0].1, x1: poly[0].0, y1: poly[0].1 };
    for p in poly {
        out.x0 = out.x0.min(p.0);
        out.y0 = out.y0.min(p.1);
        out.x1 = out.x1.max(p.0);
        out.y1 = out.y1.max(p.1);
    }
    out
}

/// The interval the polygon covers along the axis, in units of the axis's length squared.
fn projection(poly: &Polygon, axis: Point) -> (f64, f64) {
    let mut lo = dot(poly[0], axis);
    let mut hi = lo;
    for &p in &poly[1..] {
        let d = dot(p, axis);
        lo = lo.min(d);
        hi = hi.max(d);
    }
    (lo, hi)
}

/// Project both polygons onto every edge normal. Returns nothing on finding a gap, or else the shortest vector
/// that pushes B out of A (zero length when they only touch).
fn sat(a: &Polygon, b: &Polygon, shapes: &TracedPlane, axes: &mut TracedGrid, reach: f64, t: &Tracer) -> Option<Point> {
    let mut best: Option<Point> = None;
    let mut best_row: Option<usize> = None;
    let mut least = 0.0; // the shortest push found so far
    let owners: [(&str, &Polygon); 2] = [("A", a), ("B", b)];
    for (owner, poly) in owners {
        for i in 0..poly.len() {
            let p = poly[i];
            let q = poly[(i + 1) % poly.len()];
            let axis: Point = (q.1 - p.1, p.0 - q.0); // the outward normal of edge p -> q
            let length2 = dot(axis, axis);
            let unit = square_root(length2);
            let (a_lo, a_hi) = projection(a, axis);
            let (b_lo, b_hi) = projection(b, axis);
            let name = format!("{}{}", owner, i + 1);
            // Distances along the axis are the projections divided by the axis's length.
            let row = axes.add_labelled_row(&name);
            axes.set_real(row, 0, a_lo / unit);
            axes.set_real(row, 1, a_hi / unit);
            axes.set_real(row, 2, b_lo / unit);
            axes.set_real(row, 3, b_hi / unit);
            // The axis through the origin, across the plane, with each projection drawn along it.
            let stretch = reach / unit;
            shapes.path(
                "axis",
                &[(-axis.0 * stretch, -axis.1 * stretch), (axis.0 * stretch, axis.1 * stretch)],
                false,
                None,
            );
            shapes.path(
                "A on axis",
                &[
                    (axis.0 * a_lo / length2, axis.1 * a_lo / length2),
                    (axis.0 * a_hi / length2, axis.1 * a_hi / length2),
                ],
                false,
                "frontier",
            );
            shapes.path(
                "B on axis",
                &[
                    (axis.0 * b_lo / length2, axis.1 * b_lo / length2),
                    (axis.0 * b_hi / length2, axis.1 * b_hi / length2),
                ],
                false,
                "tree",
            );
            // B can leave by moving along the axis either way; the shorter way is the overlap.
            let forward = a_hi - b_lo;
            let backward = b_hi - a_lo;
            let overlap = forward.min(backward);
            if overlap < 0.0 {
                axes.set_text(row, 4, "gap");
                axes.mark(row, 4, "rejected");
                t.note(format!("Axis {name} shows a gap: a line along edge {name} separates the shapes"));
                return None;
            }
            let depth = overlap / unit;
            axes.set_real(row, 4, depth);
            if best.is_none() || depth < least {
                if let Some(best_row) = best_row {
                    axes.mark(best_row, 4, "idle");
                }
                least = depth;
                best_row = Some(row);
                axes.mark(row, 4, "path");
                let sign = if forward <= backward { 1.0 } else { -1.0 };
                best = Some((sign * axis.0 * overlap / length2, sign * axis.1 * overlap / length2));
            }
        }
    }
    shapes.path("axis", &[], false, None);
    shapes.path("A on axis", &[], false, None);
    shapes.path("B on axis", &[], false, None);
    best
}

/// The vertex furthest in direction d; ties go to the earlier vertex.
fn support(poly: &Polygon, d: Point) -> Point {
    let mut best = poly[0];
    for &p in &poly[1..] {
        if dot(p, d) > dot(best, d) {
            best = p;
        }
    }
    best
}

fn whole(x: f64) -> String {
    if x >= 0.0 { (x as i64).to_string() } else { format!("-{}", (-x) as i64) }
}

fn point_text(p: Point) -> String {
    format!("({}, {})", whole(p.0), whole(p.1))
}

/// Whether the closed polygons meet: does A - B contain the origin? Nothing if it gives up after MAX_STEPS.
fn gjk(a: &Polygon, b: &Polygon, diff: &TracedPlane, t: &Tracer) -> Option<bool> {
    let minkowski = |d: Point| {
        let p = support(a, d);
        let q = support(b, (-d.0, -d.1));
        (p.0 - q.0, p.1 - q.1)
    };
    let mut d: Point = (1.0, 0.0);
    let mut simplex: Vec<Point> = vec![minkowski(d)];
    diff.path("simplex", &simplex, false, "active");
    if simplex[0].0 == 0.0 && simplex[0].1 == 0.0 {
        return Some(true);
    }
    d = (-simplex[0].0, -simplex[0].1);
    for _ in 0..MAX_STEPS {
        let last = simplex[simplex.len() - 1];
        diff.path("direction", &[last, (last.0 + d.0 * 0.5, last.1 + d.1 * 0.5)], false, "frontier");
        let p = minkowski(d);
        t.set("support", point_text(p));
        if dot(p, d) < 0.0 {
            diff.path("direction", &[], false, None);
            t.note("The furthest point of A - B in that direction stops short of the origin: the shapes are apart");
            return Some(false);
        }
        simplex.push(p);
        diff.path("simplex", &simplex, simplex.len() == 3, "active");
        if simplex.len() == 2 {
            let q = simplex[0];
            let newest = simplex[1];
            let edge: Point = (q.0 - newest.0, q.1 - newest.1);
            let to_origin: Point = (-newest.0, -newest.1);
            let turn = cross(edge, to_origin);
            if turn == 0.0 {
                // the origin is on the line through the two points, and between them
                diff.path("direction", &[], false, None);
                t.note("The origin lies on the segment between the two points: A - B reaches it, so the shapes meet");
                return Some(true);
            }
            d = if turn > 0.0 { (-edge.1, edge.0) } else { (edge.1, -edge.0) };
        } else {
            let c = simplex[0];
            let q = simplex[1];
            let newest = simplex[2];
            let to_origin: Point = (-newest.0, -newest.1);
            let ab: Point = (q.0 - newest.0, q.1 - newest.1);
            let ac: Point = (c.0 - newest.0, c.1 - newest.1);
            let ab_out: Point = if cross(ab, ac) < 0.0 { (-ab.1, ab.0) } else { (ab.1, -ab.0) }; // away from c
            let ac_out: Point = if cross(ac, ab) < 0.0 { (-ac.1, ac.0) } else { (ac.1, -ac.0) }; // away from q
            if dot(ab_out, to_origin) > 0.0 {
                simplex = vec![q, newest];
                d = ab_out;
            } else if dot(ac_out, to_origin) > 0.0 {
                simplex = vec![c, newest];
                d = ac_out;
            } else {
                diff.path("direction", &[], false, None);
                t.note("The triangle holds the origin: A - B contains it, so the shapes meet");
                return Some(true);
            }
            diff.path("simplex", &simplex, false, "active");
        }
    }
    None
}

fn turns_left(chain: &Polygon, p: Point) -> bool {
    let a = chain[chain.len() - 2];
    let b = chain[chain.len() - 1];
    cross((b.0 - a.0, b.1 - a.1), (p.0 - a.0, p.1 - a.1)) > 0.0
}

/// The convex hull, counterclockwise (Andrew's monotone chain).
fn hull(mut pts: Polygon) -> Polygon {
    pts.sort_by(|p, q| p.partial_cmp(q).unwrap());
    pts.dedup();
    if pts.len() < 3 {
        return pts;
    }
    let mut lower: Polygon = Vec::new();
    let mut upper: Polygon = Vec::new();
    for &p in &pts {
        while lower.len() >= 2 && !turns_left(&lower, p) {
            lower.pop();
        }
        lower.push(p);
    }
    for &p in pts.iter().rev() {
        while upper.len() >= 2 && !turns_left(&upper, p) {
            upper.pop();
        }
        upper.push(p);
    }
    let mut out: Polygon = lower[..lower.len() - 1].to_vec();
    out.extend_from_slice(&upper[..upper.len() - 1]);
    out
}

/// A square view around the points and the origin, with a margin.
fn bounds(points: &Polygon) -> (f64, f64) {
    let mut lo: f64 = 0.0;
    let mut hi: f64 = 0.0;
    for &(x, y) in points {
        lo = lo.min(x).min(y);
        hi = hi.max(x).max(y);
    }
    (lo - 2.0, hi + 2.0)
}

fn square(lo: f64, hi: f64) -> Json {
    Json::object(vec![
        ("x_min", Json::from(lo)),
        ("x_max", Json::from(hi)),
        ("y_min", Json::from(lo)),
        ("y_max", Json::from(hi)),
    ])
}

fn read(list: &Json) -> Polygon {
    list.as_array().iter().map(|p| (p[0].as_f64(), p[1].as_f64())).collect()
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "A");
    t.legend("tree", "B");
    t.legend("active", "Simplex");
    t.legend("path", "Push-out");
    let a = read(&input["a"]);
    let b = read(&input["b"]);
    let mut both = a.clone();
    both.extend_from_slice(&b);
    let (lo, hi) = bounds(&both);
    let shapes = t.plane("shapes", &square(lo, hi));
    shapes.path_fill("A", &a, false, "frontier", true);
    shapes.path_fill("B", &b, false, "tree", true);

    // Broad phase: boxes are cheap to compare, and boxes that miss each other prove the shapes miss.
    let ba = bounding_box(&a);
    let bb = bounding_box(&b);
    shapes.path("box A", &[(ba.x0, ba.y0), (ba.x1, ba.y0), (ba.x1, ba.y1), (ba.x0, ba.y1)], true, "frontier");
    shapes.path("box B", &[(bb.x0, bb.y0), (bb.x1, bb.y0), (bb.x1, bb.y1), (bb.x0, bb.y1)], true, "tree");
    if ba.x1 < bb.x0 || bb.x1 < ba.x0 || ba.y1 < bb.y0 || bb.y1 < ba.y0 {
        t.note("The bounding boxes do not overlap: the shapes cannot touch, and no closer test is needed");
        return;
    }
    t.note("The bounding boxes overlap, so look closer");

    let mut axes = t.table("axes", NO_LABELS, &["A from", "A to", "B from", "B to", "overlap"]);
    let push = sat(&a, &b, &shapes, &mut axes, hi - lo, t);
    if let Some(push) = push {
        let length2 = dot(push, push);
        if length2 == 0.0 {
            t.note("Every axis overlaps, the least by nothing: the shapes touch");
        } else {
            let moved: Polygon = b.iter().map(|p| (p.0 + push.0, p.1 + push.1)).collect();
            shapes.path("push-out", &[(0.0, 0.0), push], false, "path");
            shapes.path("B pushed out", &moved, true, "path");
            t.note(format!(
                "Every axis overlaps: they collide. Pushing B by ({}, {}), {} long, separates them",
                decimal(push.0),
                decimal(push.1),
                decimal(square_root(length2))
            ));
        }
    }

    let mut all: Polygon = Vec::new();
    for p in &a {
        for q in &b {
            all.push((p.0 - q.0, p.1 - q.1));
        }
    }
    let differences = hull(all);
    let (dlo, dhi) = bounds(&differences);
    let mut diff = t.plane("A - B", &square(dlo, dhi));
    diff.path_fill("A - B", &differences, false, "visited", true);
    let origin = diff.add_with(0.0, 0.0, "origin", "diamond");
    diff.mark(origin, "target");
    t.note("GJK: does A - B contain the origin?");
    let met = gjk(&a, &b, &diff, t);
    t.set(
        "GJK",
        match met {
            Some(true) => "meet",
            Some(false) => "apart",
            None => "no answer",
        },
    );
}
