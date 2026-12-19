//! Random walks on the square lattice: at every step, move one unit up, right, down or left at random.
//!
//! After n steps a walker is typically about the square root of n from where it started, not n:
//! the steps point every which way and mostly cancel. A self-avoiding walk never steps onto a site
//! it has already visited, and so can walk itself into a dead end.

use std::collections::BTreeSet;

use algoviz::prelude::*;

const DX: [i64; 4] = [0, 1, 0, -1]; // up, right, down, left
const DY: [i64; 4] = [1, 0, -1, 0];
const TRAILS: [&str; 4] = ["tree", "active", "done", "pivot"]; // a colour for each walker's trail

fn trail_name(k: usize) -> String {
    format!("walker {}", k + 1)
}

/// Several independent walkers, all starting at the origin and stepping together. Returns where they end.
fn random_walks(
    plane: &mut TracedPlane,
    chart: &TracedPlot,
    walkers: usize,
    steps: i64,
    prng: &mut Prng,
) -> Vec<(i64, i64)> {
    let mut x = vec![0i64; walkers];
    let mut y = vec![0i64; walkers];
    let mut points = Vec::new();
    for k in 0..walkers {
        points.push(plane.add(0, 0));
        plane.group(points[k], k);
        plane.path(&trail_name(k), &[(0.0, 0.0)], false, TRAILS[k % TRAILS.len()]);
    }
    for n in 1..=steps {
        let mut total = 0; // the sum of the squared distances from the origin
        for k in 0..walkers {
            let d = prng.next_int(4usize);
            x[k] += DX[d];
            y[k] += DY[d];
            plane.move_to(points[k], x[k], y[k]);
            plane.extend(&trail_name(k), x[k], y[k]);
            total += x[k] * x[k] + y[k] * y[k];
        }
        chart.add("distance", n, (total as f64 / walkers as f64).sqrt());
        chart.add("√n", n, (n as f64).sqrt());
    }
    let mut ends = Vec::new();
    for k in 0..walkers {
        ends.push((x[k], y[k]));
    }
    ends
}

/// One walker that only steps onto sites it has not visited. Stops after `steps` or when it is trapped.
/// Returns the sites it visited, in order.
fn self_avoiding_walk(
    plane: &mut TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
    steps: i64,
    prng: &mut Prng,
) -> Vec<(i64, i64)> {
    let mut x = 0i64;
    let mut y = 0i64;
    let mut visited = BTreeSet::from([(0i64, 0i64)]);
    let mut sites = vec![(0i64, 0i64)];
    let walker = plane.add(0, 0);
    plane.group(walker, 0);
    plane.path(&trail_name(0), &[(0.0, 0.0)], false, TRAILS[0]);
    for n in 1..=steps {
        let mut free = Vec::new();
        for d in 0..4 {
            if !visited.contains(&(x + DX[d], y + DY[d])) {
                free.push(d);
            }
        }
        if free.is_empty() {
            plane.mark(walker, "rejected");
            t.note(format!("Trapped after {} steps: every neighbouring site has been visited already.", n - 1));
            break;
        }
        let d = free[prng.next_int(free.len())];
        x += DX[d];
        y += DY[d];
        visited.insert((x, y));
        sites.push((x, y));
        plane.move_to(walker, x, y);
        plane.extend(&trail_name(0), x, y);
        t.set("choices", free.len());
        chart.add("distance", n, ((x * x + y * y) as f64).sqrt());
        chart.add("√n", n, (n as f64).sqrt());
    }
    sites
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("lattice", &input["plane"]);
    let chart = t.plot("distance", &["distance", "√n"], "steps", "distance from the start");
    let mut prng = Prng::new(input["seed"].as_i64() as u64);
    if input["self_avoiding"].as_bool() {
        self_avoiding_walk(&mut plane, &chart, t, input["steps"].as_i64(), &mut prng);
    } else {
        random_walks(&mut plane, &chart, input["walkers"].as_usize(), input["steps"].as_i64(), &mut prng);
    }
}
