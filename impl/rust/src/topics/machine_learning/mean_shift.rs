//! Mean shift: move a window to the mean of the points inside it until it stops; where it stops is a peak of the density.

use algoviz::prelude::*;

const SIDES: i64 = 32;

type Line = Vec<(f64, f64)>;

/// A polygon of SIDES corners standing in for the window's edge.
fn circle(x: f64, y: f64, radius: f64) -> Line {
    let mut corners = Line::new();
    for k in 0..SIDES {
        let angle = 2.0 * fmath::PI * k as f64 / SIDES as f64;
        corners.push((x + radius * fmath::cos(angle), y + radius * fmath::sin(angle)));
    }
    corners
}

/// The density that a flat window climbs: every point within `reach` adds 1 - (distance / reach)².
fn density(xs: &[f64], ys: &[f64], reach: f64, x: f64, y: f64) -> f64 {
    let mut total = 0.0;
    for i in 0..xs.len() {
        let dx = x - xs[i];
        let dy = y - ys[i];
        let closeness = 1.0 - (dx * dx + dy * dy) / (reach * reach);
        if closeness > 0.0 {
            total += closeness;
        }
    }
    total
}

/// The mean of the points within `reach` of (x, y), and how many there are. Distances are compared squared.
fn window_mean(xs: &[f64], ys: &[f64], reach: f64, x: f64, y: f64) -> (f64, f64, i64) {
    let mut sum_x = 0.0;
    let mut sum_y = 0.0;
    let mut count = 0;
    for i in 0..xs.len() {
        let dx = xs[i] - x;
        let dy = ys[i] - y;
        if dx * dx + dy * dy <= reach * reach {
            sum_x += xs[i];
            sum_y += ys[i];
            count += 1;
        }
    }
    if count == 0 {
        return (x, y, 0);
    }
    (sum_x / count as f64, sum_y / count as f64, count)
}

/// Climb from every point in turn. Return the number of the peak each point climbs to.
fn mean_shift(plane: &mut TracedPlane, t: &Tracer, points: &[usize], reach: f64, max_steps: i64) -> Vec<usize> {
    let mut xs = Vec::new();
    let mut ys = Vec::new();
    for &p in points {
        xs.push(plane.x(p));
        ys.push(plane.y(p));
    }
    let mut peaks: Vec<usize> = Vec::new();
    let mut assignment = Vec::new();
    for i in 0..points.len() {
        plane.mark(points[i], "active");
        let mut x = xs[i];
        let mut y = ys[i];
        let climber = plane.add_with(x, y, None, "diamond");
        plane.path("window", &circle(x, y, reach), true, "active");
        plane.path("climb", &[(x, y)], false, "path");
        for _step in 1..=max_steps {
            let (next_x, next_y, count) = window_mean(&xs, &ys, reach, x, y);
            t.set("in window", count);
            if next_x == x && next_y == y {
                break; // the window is already centred on the mean of what it holds: a peak
            }
            x = next_x;
            y = next_y;
            plane.move_to(climber, x, y);
            plane.extend("climb", x, y);
            plane.path("window", &circle(x, y, reach), true, "active");
        }

        // Peaks closer together than half a window are the same peak, reached by different routes.
        let mut found: Option<usize> = None;
        for (k, &peak) in peaks.iter().enumerate() {
            let dx = plane.x(peak) - x;
            let dy = plane.y(peak) - y;
            if found.is_none() && dx * dx + dy * dy < reach * reach / 4.0 {
                found = Some(k);
            }
        }
        let found = match found {
            Some(k) => {
                plane.remove(climber);
                k
            }
            None => {
                let k = peaks.len();
                peaks.push(climber);
                plane.group(climber, k);
                t.set("peaks", peaks.len());
                k
            }
        };
        plane.mark(points[i], "idle");
        plane.group(points[i], found);
        assignment.push(found);
    }
    plane.path("window", &[], false, None);
    plane.path("climb", &[], false, None);
    assignment
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "Window");
    t.legend("path", "Climb");
    let mut plane = t.plane("data", &input["plane"]);
    let mut xs = Vec::new();
    let mut ys = Vec::new();
    for at in input["points"].as_array() {
        xs.push(at[0].as_f64());
        ys.push(at[1].as_f64());
    }
    let reach = input["bandwidth"].as_f64();
    plane.set_field(31, 31, |x, y| density(&xs, &ys, reach, x, y), input["relief"].as_bool());
    let mut points = Vec::new();
    for i in 0..xs.len() {
        points.push(plane.add(xs[i], ys[i]));
    }
    t.set("bandwidth", reach);
    mean_shift(&mut plane, t, &points, reach, input["max_steps"].as_i64());
}
