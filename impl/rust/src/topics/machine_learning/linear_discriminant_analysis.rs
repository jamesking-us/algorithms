//! Linear discriminant analysis: the direction that best separates two classes, and a threshold on it.
//!
//! Fisher's idea: project the points onto a line so that the two class means land far apart while each class
//! stays tightly packed. That direction is w = S_w^-1 (mean B - mean A), where S_w, the within-class scatter,
//! adds up how each class spreads around its own mean. A point is put in class B when its projection lies past
//! the midpoint of the two projected means. Principal component analysis, which ignores the classes, is drawn
//! for comparison: it follows the spread of all the points, which need not separate them at all.

use algoviz::prelude::*;

const NAMES: [&str; 2] = ["A", "B"];

#[derive(Clone, Copy)]
struct Vector {
    x: f64,
    y: f64,
}

/// The symmetric scatter matrix [[xx, xy], [xy, yy]], as its three different entries.
struct Scatter {
    xx: f64,
    xy: f64,
    yy: f64,
}

/// The mean of the points of class k.
fn class_mean(plane: &TracedPlane, points: &[usize], labels: &[usize], k: usize) -> Vector {
    let mut sum_x = 0.0;
    let mut sum_y = 0.0;
    let mut count = 0;
    for i in 0..points.len() {
        if labels[i] == k {
            sum_x += plane.x(points[i]);
            sum_y += plane.y(points[i]);
            count += 1;
        }
    }
    Vector { x: sum_x / count as f64, y: sum_y / count as f64 }
}

/// S_w: for every point, the outer product of its offset from its own class mean, summed.
fn within_scatter(
    plane: &TracedPlane,
    scatter: &mut TracedGrid,
    points: &[usize],
    labels: &[usize],
    means: &[Vector],
) -> Scatter {
    let mut xx = 0.0;
    let mut xy = 0.0;
    let mut yy = 0.0;
    for i in 0..points.len() {
        let mean = &means[labels[i]];
        let dx = plane.x(points[i]) - mean.x;
        let dy = plane.y(points[i]) - mean.y;
        xx += dx * dx;
        xy += dx * dy;
        yy += dy * dy;
    }
    scatter.set_real(0, 0, xx);
    scatter.set_real(0, 1, xy);
    scatter.set_real(1, 0, xy);
    scatter.set_real(1, 1, yy);
    Scatter { xx, xy, yy }
}

/// w = S_w^-1 d for the difference d of the means, scaled to length 1.
///
/// The inverse of [[a, b], [b, c]] is [[c, -b], [-b, a]] / (a c - b^2). If S_w cannot be inverted (every
/// class lies on a line), the difference of the means itself is used.
fn fisher_direction(s: &Scatter, dx: f64, dy: f64) -> Vector {
    let det = s.xx * s.yy - s.xy * s.xy;
    let mut wx = dx;
    let mut wy = dy;
    if det > 0.0 {
        wx = (s.yy * dx - s.xy * dy) / det;
        wy = (s.xx * dy - s.xy * dx) / det;
    }
    let length = (wx * wx + wy * wy).sqrt();
    if length == 0.0 {
        return Vector { x: 1.0, y: 0.0 };
    }
    Vector { x: wx / length, y: wy / length }
}

/// The direction of greatest spread of all the points together, ignoring the classes.
///
/// For the covariance [[a, b], [b, c]] the largest eigenvalue is m + sqrt(((a - c) / 2)^2 + b^2) with
/// m = (a + c) / 2, and (b, lambda - a) or (lambda - c, b) points along it.
fn principal_direction(plane: &TracedPlane, points: &[usize]) -> Vector {
    let mut sum_x = 0.0;
    let mut sum_y = 0.0;
    for &p in points {
        sum_x += plane.x(p);
        sum_y += plane.y(p);
    }
    let mean_x = sum_x / points.len() as f64;
    let mean_y = sum_y / points.len() as f64;
    let mut a = 0.0;
    let mut b = 0.0;
    let mut c = 0.0;
    for &p in points {
        let dx = plane.x(p) - mean_x;
        let dy = plane.y(p) - mean_y;
        a += dx * dx;
        b += dx * dy;
        c += dy * dy;
    }
    let half = (a - c) / 2.0;
    let largest = (a + c) / 2.0 + (half * half + b * b).sqrt();
    let v = if a >= c { Vector { x: largest - c, y: b } } else { Vector { x: b, y: largest - a } };
    let length = (v.x * v.x + v.y * v.y).sqrt();
    if length == 0.0 {
        return Vector { x: 1.0, y: 0.0 };
    }
    Vector { x: v.x / length, y: v.y / length }
}

/// Two ends of the line through c along v, far enough apart to cross the whole plane.
fn line_along(plane: &TracedPlane, c: Vector, v: Vector) -> Vec<(f64, f64)> {
    let reach = (plane.x_max() - plane.x_min()) + (plane.y_max() - plane.y_min());
    vec![(c.x - reach * v.x, c.y - reach * v.y), (c.x + reach * v.x, c.y + reach * v.y)]
}

/// Put each point in class B when its projection lies past the midpoint of the projected means.
/// Returns the points that land in the wrong class.
fn misclassified(plane: &TracedPlane, points: &[usize], labels: &[usize], means: &[Vector], v: Vector) -> Vec<usize> {
    let threshold = ((means[0].x + means[1].x) / 2.0) * v.x + ((means[0].y + means[1].y) / 2.0) * v.y;
    let b_high = (means[1].x - means[0].x) * v.x + (means[1].y - means[0].y) * v.y >= 0.0; // which side is B?
    let mut wrong = Vec::new();
    for i in 0..points.len() {
        let along = plane.x(points[i]) * v.x + plane.y(points[i]) * v.y;
        let guess = if (along > threshold) == b_high { 1 } else { 0 };
        if guess != labels[i] {
            wrong.push(points[i]);
        }
    }
    wrong
}

/// Move every point to the nearest point of the line through c along v: one number instead of two.
fn project(plane: &mut TracedPlane, points: &[usize], c: Vector, v: Vector) {
    for &p in points {
        let along = (plane.x(p) - c.x) * v.x + (plane.y(p) - c.y) * v.y;
        plane.move_to(p, c.x + along * v.x, c.y + along * v.y);
    }
}

/// Find the discriminant direction and its decision boundary, compare it with PCA's, and project onto it.
fn lda(plane: &mut TracedPlane, scatter: &mut TracedGrid, t: &Tracer, points: &[usize], labels: &[usize]) -> Vector {
    let means = [class_mean(plane, points, labels, 0), class_mean(plane, points, labels, 1)];
    for (k, mean) in means.iter().enumerate() {
        let centre = plane.add_with(mean.x, mean.y, format!("mean {}", NAMES[k]).as_str(), "diamond");
        plane.group(centre, k);
    }
    let s = within_scatter(plane, scatter, points, labels, &means);

    let w = fisher_direction(&s, means[1].x - means[0].x, means[1].y - means[0].y);
    let mid = Vector { x: (means[0].x + means[1].x) / 2.0, y: (means[0].y + means[1].y) / 2.0 };
    plane.path("LDA direction", &line_along(plane, mid, w), false, "path");
    t.set("threshold", mid.x * w.x + mid.y * w.y);
    // The boundary is the line through the midpoint at right angles to w: one side is A, the other B.
    plane.path("boundary", &line_along(plane, mid, Vector { x: -w.y, y: w.x }), false, "done");
    let wrong = misclassified(plane, points, labels, &means, w);
    if !wrong.is_empty() {
        plane.mark_all(&wrong, "rejected");
    }
    t.set("errors along LDA", wrong.len());

    let p = principal_direction(plane, points);
    plane.path("PCA direction", &line_along(plane, mid, p), false, "visited");
    t.set("errors along PCA", misclassified(plane, points, labels, &means, p).len());

    project(plane, points, mid, w);
    w
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("path", "LDA direction");
    t.legend("done", "Boundary");
    t.legend("visited", "PCA direction");
    t.legend("rejected", "Misclassified");
    let mut plane = t.plane("data", &input["plane"]);
    let mut points = Vec::new();
    let mut labels = Vec::new();
    for k in 0..2 {
        for item in input["classes"][k].as_array() {
            let p = plane.add(item[0].as_f64(), item[1].as_f64());
            plane.group(p, k);
            points.push(p);
            labels.push(k);
        }
    }
    let mut scatter = t.table("within-class scatter", &["x", "y"], &["x", "y"]);
    lda(&mut plane, &mut scatter, t, &points, &labels);
}
