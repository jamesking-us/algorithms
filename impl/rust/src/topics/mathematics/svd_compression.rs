//! Singular value decomposition of a small grey image, and compression by keeping its first k layers.
//!
//! Any m-by-n matrix A is a sum of rank-one layers sigma * u * v^T, with orthonormal columns u, orthonormal
//! rows v and sigma >= 0 in decreasing order. Find them one at a time: power iteration on A^T A gives the
//! row pattern v of the strongest layer, A v gives sigma * u, and subtracting the layer (deflation) leaves a
//! residual whose strongest layer is the next one. Keeping the first k layers stores k * (m + n + 1)
//! numbers instead of m * n, and the error is exactly what the residual still holds.

use algoviz::prelude::*;

type Matrix = Vec<Vec<f64>>;

const MAX_STEPS: i64 = 500; // power iteration steps allowed per layer
const SETTLED: f64 = 1e-12; // a step that moves the unit vector v by less than this (squared) ends the iteration
const EMPTY: f64 = 1e-20; // a residual holding less than this share of the image's energy is treated as zero
const SHARP: usize = 3; // field samples along each side of a pixel, so that pixels show as blocks

/// The ranks whose storage and error are spelled out.
fn shown(k: i64) -> bool {
    k == 1 || k == 2 || k == 4 || k == 8
}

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

/// The number to one decimal place, written the same way in every language.
fn decimal(value: f64) -> String {
    let tenths = (value * 10.0 + 0.5) as i64;
    format!("{}.{}", tenths / 10, tenths % 10)
}

/// The sum of the squares of all entries (the squared Frobenius norm), in reading order.
fn energy(a: &Matrix) -> f64 {
    let mut total = 0.0;
    for row in a {
        for &x in row {
            total += x * x;
        }
    }
    total
}

fn sum_of_squares(x: &[f64]) -> f64 {
    let mut total = 0.0;
    for &value in x {
        total += value * value;
    }
    total
}

struct Layer {
    sigma: f64,
    u: Vec<f64>,
    v: Vec<f64>,
    steps: i64,
}

/// Power iteration on A^T A from the unit vector v. Returns sigma, u, v and the number of steps taken.
fn top_layer(a: &Matrix, mut v: Vec<f64>) -> Layer {
    let (m, n) = (a.len(), a[0].len());
    let mut steps = 0;
    while steps < MAX_STEPS {
        steps += 1;
        let mut w = vec![0.0; m]; // w = A v
        for i in 0..m {
            for j in 0..n {
                w[i] += a[i][j] * v[j];
            }
        }
        let mut z = vec![0.0; n]; // z = A^T w = A^T A v
        for j in 0..n {
            for i in 0..m {
                z[j] += a[i][j] * w[i];
            }
        }
        let length = square_root(sum_of_squares(&z));
        if length == 0.0 {
            break;
        }
        let mut moved = 0.0;
        for j in 0..n {
            z[j] /= length;
            moved += (z[j] - v[j]) * (z[j] - v[j]);
        }
        v = z;
        if moved <= SETTLED {
            break;
        }
    }
    let mut u = vec![0.0; m]; // u = A v / sigma
    for i in 0..m {
        for j in 0..n {
            u[i] += a[i][j] * v[j];
        }
    }
    let sigma = square_root(sum_of_squares(&u));
    if sigma > 0.0 {
        for x in u.iter_mut() {
            *x /= sigma;
        }
    }
    Layer { sigma, u, v, steps }
}

/// The value rounded to two decimal places, for display.
fn hundredths(value: f64) -> f64 {
    let steps = (value.abs() * 100.0 + 0.5) as i64;
    if steps == 0 {
        return 0.0;
    }
    if value < 0.0 { -steps as f64 / 100.0 } else { steps as f64 / 100.0 }
}

/// Colour the plane with the matrix, row 0 along the top, each entry a square block.
fn show(plane: &TracedPlane, a: &Matrix, lo: f64, hi: f64) {
    let (m, n) = (a.len() as i64, a[0].len() as i64);
    plane.set_field_scaled(
        SHARP * n as usize,
        SHARP * m as usize,
        |x, y| {
            let r = m - 1 - (m - 1).min((y + 0.5) as i64);
            let c = (n - 1).min((x + 0.5) as i64);
            hundredths(a[r as usize][c as usize])
        },
        false,
        lo,
        hi,
    );
}

fn brightest_of(image: &Matrix) -> f64 {
    let mut brightest = image[0][0];
    for row in image {
        for &x in row {
            if brightest < x {
                brightest = x;
            }
        }
    }
    brightest
}

/// Where the layers are shown.
struct Views<'a> {
    sum_view: &'a TracedPlane,
    residual_view: &'a TracedPlane,
    table: &'a mut TracedGrid,
}

/// Peel off up to `ranks` layers, showing each, and return their singular values.
fn svd_compression(image: &Matrix, ranks: i64, prng: &mut Prng, views: Views, t: &Tracer) -> Vec<f64> {
    let Views { sum_view, residual_view, table } = views;
    let (m, n) = (image.len(), image[0].len());
    let mut residual = image.clone();
    let mut approx = vec![vec![0.0; n]; m];
    let total = energy(image);
    let brightest = brightest_of(image);
    let mut sigmas = Vec::new();
    for k in 1..=ranks {
        let mut start = Vec::new();
        for _ in 0..n {
            let draw = prng.next_double();
            start.push(2.0 * draw - 1.0);
        }
        let length = square_root(sum_of_squares(&start));
        for x in start.iter_mut() {
            *x /= length;
        }
        let layer = top_layer(&residual, start);
        sigmas.push(layer.sigma);
        for i in 0..m {
            for j in 0..n {
                let part = layer.sigma * layer.u[i] * layer.v[j];
                residual[i][j] -= part;
                approx[i][j] += part;
            }
        }
        show(sum_view, &approx, 0.0, brightest);
        show(residual_view, &residual, -brightest / 4.0, brightest / 4.0);
        let left = energy(&residual);
        let done = left <= EMPTY * total; // nothing left but rounding error
        let error = if done { 0.0 } else { 100.0 * square_root(left / total) };
        let numbers = k * (m + n + 1) as i64;
        let row = table.add_labelled_row(&k.to_string());
        table.set_real(row, 0, layer.sigma);
        table.set(row, 1, layer.steps);
        table.set_real(row, 2, error);
        table.set(row, 3, numbers);
        t.set("rank", k);
        if shown(k) {
            t.note(format!("Rank {k}: {numbers} numbers instead of {}, error {}%", m * n, decimal(error)));
        }
        if done {
            t.note(format!("Nothing is left: the image has rank {k}, and {k} layers rebuild it exactly"));
            break;
        }
    }
    sigmas
}

pub fn run(input: &Json, t: &Tracer) {
    let mut prng = Prng::new(input["seed"].as_u64());
    let mut image = Matrix::new();
    if input.contains("image") {
        for row in input["image"].as_array() {
            image.push(row.as_f64_vec());
        }
    } else {
        // random grey levels
        let levels = input["levels"].as_i64();
        let width = input["width"].as_i64();
        let height = input["height"].as_i64();
        for _ in 0..height {
            let mut values = Vec::new();
            for _ in 0..width {
                values.push(prng.next_int(levels) as f64);
            }
            image.push(values);
        }
    }
    let (m, n) = (image.len(), image[0].len());
    let spec = Json::object(vec![
        ("x_min", Json::from(-0.5)),
        ("x_max", Json::from(n as f64 - 0.5)),
        ("y_min", Json::from(-0.5)),
        ("y_max", Json::from(m as f64 - 0.5)),
    ]);
    let original = t.plane("image", &spec);
    let sum_view = t.plane("sum of layers", &spec);
    let residual_view = t.plane("residual", &spec);
    let mut table = t.table("layers", NO_LABELS, &["sigma", "steps", "error %", "numbers"]);
    let brightest = brightest_of(&image);
    if brightest == 0.0 {
        t.note("The image is black all over: there is nothing to compress");
        return;
    }
    show(&original, &image, 0.0, brightest);
    t.note(format!("The image: {m} rows of {n} grey levels, {} numbers", m * n));
    let views = Views { sum_view: &sum_view, residual_view: &residual_view, table: &mut table };
    svd_compression(&image, input["ranks"].as_i64(), &mut prng, views, t);
}
