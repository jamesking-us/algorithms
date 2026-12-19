//! t-SNE: lay out high-dimensional points on a plane so that each point keeps roughly the same near neighbours.
//!
//! First, for every pair of points, an affinity p_ij says how strongly they are neighbours in the original
//! space: a bell curve around each point, its width chosen so that every point has about `perplexity`
//! effective neighbours. Then the points start at random on the plane, where the affinity q_ij is measured
//! with a heavy-tailed curve, 1 / (1 + distance^2). Gradient descent moves the points to make q match p:
//! pairs with p > q attract, pairs with p < q repel. The heavy tail lets far-apart clusters drift well apart.

use algoviz::prelude::*;

type Vector = Vec<f64>;
type Matrix = Vec<Vector>;

fn squared_distances(data: &Matrix) -> Matrix {
    let n = data.len();
    let mut result = vec![vec![0.0; n]; n];
    for i in 0..n {
        for j in 0..n {
            let mut total = 0.0;
            for d in 0..data[i].len() {
                let diff = data[i][d] - data[j][d];
                total += diff * diff;
            }
            result[i][j] = total;
        }
    }
    result
}

/// p_j|i proportional to exp(-beta * d_ij^2), and the entropy of that distribution in nats.
/// Distances are counted from the nearest neighbour's. That changes no probability, but the nearest term is
/// exp(0) = 1, so the sum cannot underflow to 0 however narrow the bell.
fn conditional_row(distances: &[f64], i: usize, beta: f64, entropy: &mut f64) -> Vector {
    let mut nearest = -1.0;
    for (j, &distance) in distances.iter().enumerate() {
        if j != i && (nearest < 0.0 || distance < nearest) {
            nearest = distance;
        }
    }
    let mut row = Vec::new();
    let mut total = 0.0;
    for (j, &distance) in distances.iter().enumerate() {
        let value = if j == i { 0.0 } else { fmath::exp(-beta * (distance - nearest)) };
        row.push(value);
        total += value;
    }
    if total == 0.0 {
        *entropy = 0.0; // a point with no neighbours at all
        return row;
    }
    let mut weighted = 0.0;
    for j in 0..distances.len() {
        row[j] /= total;
        weighted += (distances[j] - nearest) * row[j];
    }
    *entropy = fmath::log(total) + beta * weighted;
    row
}

/// Find, by bisection, the width (as beta = 1 / 2 sigma^2) that gives point i the wanted perplexity.
fn calibrate(distances: &[f64], i: usize, perplexity: f64) -> Vector {
    let target = fmath::log(perplexity); // perplexity 2^H in bits is e^H in nats
    let mut beta = 1.0;
    let mut low = 0.0;
    let mut high = -1.0; // no upper bound found yet
    let mut entropy = 0.0;
    let mut row = conditional_row(distances, i, beta, &mut entropy);
    for _ in 0..50 {
        if entropy - target < 1e-5 && target - entropy < 1e-5 {
            break;
        }
        if entropy > target {
            low = beta; // too many neighbours: narrow the bell
            beta = if high < 0.0 { beta * 2.0 } else { (beta + high) / 2.0 };
        } else {
            high = beta; // too few: widen it
            beta = (beta + low) / 2.0;
        }
        row = conditional_row(distances, i, beta, &mut entropy);
    }
    row
}

/// The symmetric affinities p_ij = (p_j|i + p_i|j) / 2n, which sum to 1 over all pairs.
fn affinities(data: &Matrix, perplexity: f64, table: &mut TracedGrid) -> Matrix {
    let n = data.len();
    let distances = squared_distances(data);
    let conditional: Matrix = (0..n).map(|i| calibrate(&distances[i], i, perplexity)).collect();
    let mut p = vec![vec![0.0; n]; n];
    for i in 0..n {
        for j in 0..n {
            p[i][j] = (conditional[i][j] + conditional[j][i]) / (2.0 * n as f64);
            table.set_real(i, j, p[i][j]);
        }
    }
    p
}

/// The unnormalised 1 / (1 + d^2) for every pair on the plane; their sum goes in `total`.
fn low_affinities(plane: &TracedPlane, points: &[usize], total: &mut f64) -> Matrix {
    let n = points.len();
    let mut kernel = vec![vec![0.0; n]; n];
    *total = 0.0;
    for i in 0..n {
        for j in 0..n {
            if i != j {
                let dx = plane.x(points[i]) - plane.x(points[j]);
                let dy = plane.y(points[i]) - plane.y(points[j]);
                kernel[i][j] = 1.0 / (1.0 + dx * dx + dy * dy);
                *total += kernel[i][j];
            }
        }
    }
    kernel
}

/// KL(P || Q) = sum of p_ij * log(p_ij / q_ij): what the layout loses about the neighbourhoods.
fn divergence(p: &Matrix, kernel: &Matrix, total: f64) -> f64 {
    let mut result = 0.0;
    for i in 0..p.len() {
        for j in 0..p.len() {
            if i != j && p[i][j] > 0.0 {
                result += p[i][j] * fmath::log(p[i][j] * total / kernel[i][j]);
            }
        }
    }
    result
}

/// One step of gradient descent with momentum. Returns the divergence before the step.
fn step(
    p: &Matrix,
    plane: &mut TracedPlane,
    points: &[usize],
    velocity: &mut Matrix,
    rate: f64,
    momentum: f64,
    exaggeration: f64,
) -> f64 {
    let n = points.len();
    let mut total = 0.0;
    let kernel = low_affinities(plane, points, &mut total);
    let loss = divergence(p, &kernel, total);
    let mut gradients = Vec::new();
    for i in 0..n {
        let mut gx = 0.0;
        let mut gy = 0.0;
        for j in 0..n {
            if i != j {
                // 4 (p_ij - q_ij) / (1 + d^2) along y_i - y_j: positive pulls i towards j.
                let strength = 4.0 * (exaggeration * p[i][j] - kernel[i][j] / total) * kernel[i][j];
                gx += strength * (plane.x(points[i]) - plane.x(points[j]));
                gy += strength * (plane.y(points[i]) - plane.y(points[j]));
            }
        }
        gradients.push([gx, gy]);
    }
    for i in 0..n {
        velocity[i][0] = momentum * velocity[i][0] - rate * gradients[i][0];
        velocity[i][1] = momentum * velocity[i][1] - rate * gradients[i][1];
        let x = plane.x(points[i]) + velocity[i][0];
        let y = plane.y(points[i]) + velocity[i][1];
        plane.move_to(points[i], x, y);
    }
    loss
}

pub fn run(input: &Json, t: &Tracer) {
    let data: Matrix = input["data"].as_array().iter().map(|row| row.as_f64_vec()).collect();
    let names = input["names"].as_string_vec();
    let n = data.len();
    let mut table = t.table("affinity", &names, &names);
    let p = affinities(&data, input["perplexity"].as_f64(), &mut table);

    let mut plane = t.plane("layout", &input["plane"]);
    let mut prng = Prng::new(input["seed"].as_u64());
    let mut points = Vec::new();
    for i in 0..n {
        let x = prng.next_gaussian() * 0.1;
        let y = prng.next_gaussian() * 0.1;
        let point = plane.add_with(x, y, names[i].as_str(), "dot");
        plane.group(point, input["groups"][i].as_i64());
        points.push(point);
    }
    let chart = t.plot("divergence", &["KL divergence"], "iteration", "KL(P || Q)");

    let mut velocity = vec![vec![0.0; 2]; n];
    let iterations = input["iterations"].as_i64();
    let every = input["every"].as_i64();
    let early = input["early"].as_i64();
    let rate = input["rate"].as_f64();
    let momentum = input["momentum"].as_f64();
    t.set("exaggeration", input["exaggeration"].as_f64());
    t.pause(); // the layout is redrawn only every few iterations
    for k in 1..=iterations {
        let exaggeration = if k <= early { input["exaggeration"].as_f64() } else { 1.0 };
        if k == early + 1 {
            t.resume();
            t.set("exaggeration", 1.0);
            t.note("Early exaggeration ends: the affinities p are no longer multiplied");
            t.pause();
        }
        let loss = step(&p, &mut plane, &points, &mut velocity, rate, momentum, exaggeration);
        if k % every == 0 || k == iterations {
            t.resume();
            t.set("iteration", k);
            for &point in &points {
                let (x, y) = (plane.x(point), plane.y(point));
                plane.move_to(point, x, y);
            }
            chart.add("KL divergence", k, loss);
            t.pause();
        }
    }
    t.resume();
}
