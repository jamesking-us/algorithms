//! Contrastive learning: pull the two views of each item together and push every other item away.
//!
//! Every view has an embedding, a point on the unit circle, and the similarity of two views is the dot
//! product of their embeddings. For each view the loss is a softmax over all the other views, at a
//! temperature, that wants the partner view to win (InfoNCE). Gradient descent moves the points along the
//! circle. Here each embedding is its own free parameter; a real system trains a network that produces them.

use algoviz::prelude::*;

type Vector = [f64; 2];
type Embeddings = Vec<Vector>;

/// Newton's method for the square root, written out so every language rounds the same way.
fn square_root(x: f64) -> f64 {
    if x <= 0.0 {
        return 0.0;
    }
    let mut guess = if x > 1.0 { x } else { 1.0 };
    for _ in 0..60 {
        guess = 0.5 * (guess + x / guess);
    }
    guess
}

/// The unit vector in the direction of v.
fn onto_circle(v: Vector) -> Vector {
    let length = square_root(v[0] * v[0] + v[1] * v[1]);
    [v[0] / length, v[1] / length]
}

/// The dot product of two unit vectors: the cosine of the angle between them.
fn similarity(a: &Vector, b: &Vector) -> f64 {
    a[0] * b[0] + a[1] * b[1]
}

/// Views 2k and 2k+1 are the two views of item k.
fn partner(view: usize) -> usize {
    if view.is_multiple_of(2) { view + 1 } else { view - 1 }
}

/// The softmax over every view but i itself of similarity / temperature: how hard i looks at each.
fn attention(u: &Embeddings, i: usize, temperature: f64) -> Vec<f64> {
    let scores: Vec<f64> = u.iter().map(|other| similarity(&u[i], other) / temperature).collect();
    let mut top = scores[partner(i)];
    for (k, &score) in scores.iter().enumerate() {
        if k != i && score > top {
            top = score;
        }
    }
    let mut weights: Vec<f64> = (0..u.len()).map(|k| if k == i { 0.0 } else { fmath::exp(scores[k] - top) }).collect();
    let mut total = 0.0;
    for &w in &weights {
        total += w;
    }
    for w in weights.iter_mut() {
        *w /= total;
    }
    weights
}

/// The mean over views of -log(share of the softmax the partner gets); without the push, just -similarity / T.
fn loss(u: &Embeddings, temperature: f64, push: bool) -> f64 {
    let mut total = 0.0;
    for i in 0..u.len() {
        if push {
            total -= fmath::log(attention(u, i, temperature)[partner(i)]);
        } else {
            total -= similarity(&u[i], &u[partner(i)]) / temperature;
        }
    }
    total / u.len() as f64
}

/// The slope of the loss with respect to each embedding.
/// The loss of view i changes with the similarity s(i, k) at the rate (p(i, k) - [k is i's partner]) / T:
/// negative for the partner (raise that similarity), positive for everyone else (lower it).
fn slopes(u: &Embeddings, temperature: f64, push: bool) -> Embeddings {
    let n = u.len();
    let mut result = vec![[0.0, 0.0]; n];
    for i in 0..n {
        let p = if push { attention(u, i, temperature) } else { vec![0.0; n] };
        for k in 0..n {
            if k == i {
                continue;
            }
            let rate = (p[k] - (if k == partner(i) { 1.0 } else { 0.0 })) / (temperature * n as f64);
            // s(i, k) = u[i] . u[k] depends on both ends.
            result[i][0] += rate * u[k][0];
            result[i][1] += rate * u[k][1];
            result[k][0] += rate * u[i][0];
            result[k][1] += rate * u[i][1];
        }
    }
    result
}

/// One step of gradient descent, then every embedding is put back on the circle.
fn step(u: &mut Embeddings, temperature: f64, push: bool, rate: f64) {
    let g = slopes(u, temperature, push);
    for i in 0..u.len() {
        u[i] = onto_circle([u[i][0] - rate * g[i][0], u[i][1] - rate * g[i][1]]);
    }
}

/// The mean similarity of a view and its partner: 1 when every pair has met.
fn own_pair(u: &Embeddings) -> f64 {
    let mut total = 0.0;
    for i in 0..u.len() {
        total += similarity(&u[i], &u[partner(i)]);
    }
    total / u.len() as f64
}

/// The mean, over views, of the similarity to the closest view of a different item.
fn nearest_other(u: &Embeddings) -> f64 {
    let mut total = 0.0;
    for i in 0..u.len() {
        let mut best = -1.0;
        for k in 0..u.len() {
            if k != i && k != partner(i) {
                let s = similarity(&u[i], &u[k]);
                if best < s {
                    best = s;
                }
            }
        }
        total += best;
    }
    total / u.len() as f64
}

/// Points around the unit circle, for the picture only.
fn circle(segments: i64) -> Vec<(f64, f64)> {
    let mut points = Vec::new();
    for k in 0..segments {
        let angle = 2.0 * fmath::PI * k as f64 / segments as f64;
        points.push((fmath::cos(angle), fmath::sin(angle)));
    }
    points
}

pub fn run(input: &Json, t: &Tracer) {
    let names = input["items"].as_string_vec();
    let temperature = input["temperature"].as_f64();
    let push = input["push"].as_bool();
    let start_spread = input["start_spread"].as_f64();
    let rate = input["rate"].as_f64();
    let mut prng = Prng::new(input["seed"].as_u64());
    // An untrained start: every embedding is the same direction plus a little noise.
    let mut u = Vec::new();
    for _ in 0..2 * names.len() {
        let dx = prng.next_gaussian() * start_spread;
        let dy = prng.next_gaussian() * start_spread;
        u.push(onto_circle([1.0 + dx, dy]));
    }

    let mut plane = t.plane("embeddings", &input["plane"]);
    plane.path("unit circle", &circle(48), true, None);
    let mut points = Vec::new();
    for (i, v) in u.iter().enumerate() {
        let point = plane.add_with(v[0], v[1], format!("{}{}", names[i / 2], i % 2 + 1).as_str(), "dot");
        plane.group(point, i / 2);
        points.push(point);
    }
    let chart = t.plot("similarity", &["own pair", "nearest other item"], "epoch", "similarity");
    let loss_chart = t.plot("loss", &["loss"], "epoch", "loss");
    t.set("temperature", temperature);
    t.set("epoch", 0);
    chart.add("own pair", 0, own_pair(&u));
    chart.add("nearest other item", 0, nearest_other(&u));
    loss_chart.add("loss", 0, loss(&u, temperature, push));
    if !push {
        t.note("The push-apart term is switched off: only the pull between the two views of an item is left");
    }

    let epochs = input["epochs"].as_i64();
    let every = input["every"].as_i64();
    for epoch in 1..=epochs {
        step(&mut u, temperature, push, rate);
        if epoch % every == 0 || epoch == epochs {
            t.set("epoch", epoch);
            for (i, v) in u.iter().enumerate() {
                plane.move_to(points[i], v[0], v[1]);
            }
            chart.add("own pair", epoch, own_pair(&u));
            chart.add("nearest other item", epoch, nearest_other(&u));
            loss_chart.add("loss", epoch, loss(&u, temperature, push));
        }
    }

    let pair = own_pair(&u);
    let other = nearest_other(&u);
    t.set("own pair", pair);
    t.set("nearest other item", other);
    // With the items spread evenly round the circle, neighbours would be this similar and no more.
    let even = fmath::cos(2.0 * fmath::PI / names.len() as f64);
    if other > 0.9 {
        t.note("Other items are as close as the partner: the embedding cannot tell items apart");
    } else if pair > 0.9 && other > even + 0.15 {
        t.note("Each pair has met, but the items are still crowded together, not spread evenly round the circle: the push apart has been weak");
    } else if pair > 0.9 {
        t.note("Each pair has met and the items stand apart: similarity now means same item");
    } else {
        t.note("The pairs have not met yet");
    }
}
