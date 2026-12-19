//! Principal component analysis: find the direction along which the data varies most, and measure every point along it.

use algoviz::prelude::*;

/// The covariance matrix [[xx, xy], [xy, yy]], as its three different entries.
struct Covariance {
    xx: f64,
    xy: f64,
    yy: f64,
}

#[derive(Clone, Copy)]
struct Vector {
    x: f64,
    y: f64,
}

/// Move the data so that its mean sits at the origin: PCA is about spread, not position.
fn centre(plane: &mut TracedPlane, points: &[usize]) {
    let mut sum_x = 0.0;
    let mut sum_y = 0.0;
    for &p in points {
        sum_x += plane.x(p);
        sum_y += plane.y(p);
    }
    let mean_x = sum_x / points.len() as f64;
    let mean_y = sum_y / points.len() as f64;
    let mean = plane.add_with(mean_x, mean_y, "mean", "diamond");
    for &p in points {
        plane.move_to(p, plane.x(p) - mean_x, plane.y(p) - mean_y);
    }
    plane.move_to(mean, 0.0, 0.0);
}

/// The covariance matrix of centred data.
fn covariance(plane: &TracedPlane, points: &[usize]) -> Covariance {
    let mut xx = 0.0;
    let mut xy = 0.0;
    let mut yy = 0.0;
    for &p in points {
        xx += plane.x(p) * plane.x(p);
        xy += plane.x(p) * plane.y(p);
        yy += plane.y(p) * plane.y(p);
    }
    let divisor = (points.len().max(2) - 1) as f64;
    Covariance { xx: xx / divisor, xy: xy / divisor, yy: yy / divisor }
}

/// The variance of the data measured along the unit vector v: v · (C v).
fn variance_along(c: &Covariance, v: &Vector) -> f64 {
    v.x * (c.xx * v.x + c.xy * v.y) + v.y * (c.xy * v.x + c.yy * v.y)
}

/// Two ends of the line through the origin along v, far enough apart to cross the whole plane.
fn line_through_origin(plane: &TracedPlane, v: &Vector) -> Vec<(f64, f64)> {
    let reach = (plane.x_max() - plane.x_min()) + (plane.y_max() - plane.y_min());
    vec![(-reach * v.x, -reach * v.y), (reach * v.x, reach * v.y)]
}

/// Power iteration: multiply a vector by the matrix and rescale it to length 1, until it stops turning.
///
/// Each multiplication stretches the vector most along the direction of greatest variance, so
/// that direction takes over. Returns the unit vector it settles on.
fn first_component(
    plane: &TracedPlane,
    t: &Tracer,
    c: &Covariance,
    start: Vector,
    max_iterations: i64,
    tolerance: f64,
) -> Vector {
    let mut length = (start.x * start.x + start.y * start.y).sqrt();
    let mut v = Vector { x: start.x / length, y: start.y / length };
    plane.path("direction", &line_through_origin(plane, &v), false, None);
    t.set("variance along it", variance_along(c, &v));
    for iteration in 1..=max_iterations {
        let mut w = Vector { x: c.xx * v.x + c.xy * v.y, y: c.xy * v.x + c.yy * v.y };
        length = (w.x * w.x + w.y * w.y).sqrt();
        if length == 0.0 {
            break; // no variance in this direction at all: nothing to follow
        }
        w.x /= length;
        w.y /= length;
        let turned = (w.x - v.x) * (w.x - v.x) + (w.y - v.y) * (w.y - v.y);
        v = w;
        t.set("iteration", iteration);
        plane.path("direction", &line_through_origin(plane, &v), false, None);
        t.set("variance along it", variance_along(c, &v));
        if turned < tolerance * tolerance {
            break;
        }
    }
    v
}

/// Replace each point by the nearest point of the line: one coordinate along v instead of two.
fn project(plane: &mut TracedPlane, points: &[usize], v: &Vector) -> Vec<f64> {
    let mut scores = Vec::new();
    for &p in points {
        let along = plane.x(p) * v.x + plane.y(p) * v.y;
        plane.move_to(p, along * v.x, along * v.y);
        scores.push(along);
    }
    scores
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("data", &input["plane"]);
    let mut points = Vec::new();
    for item in input["points"].as_array() {
        points.push(plane.add(item[0].as_f64(), item[1].as_f64()));
    }
    centre(&mut plane, &points);
    let c = covariance(&plane, &points);
    t.set("variance of x", c.xx);
    t.set("variance of y", c.yy);
    t.set("covariance", c.xy);
    let start = Vector { x: input["start"][0].as_f64(), y: input["start"][1].as_f64() };
    let max_iterations = input["max_iterations"].as_i64();
    let v = first_component(&plane, t, &c, start, max_iterations, input["tolerance"].as_f64());
    project(&mut plane, &points, &v);
    if c.xx + c.yy > 0.0 {
        t.set("share of variance kept", variance_along(&c, &v) / (c.xx + c.yy));
    }
}
