//! Active learning: let the model choose which points to have labelled, one at a time.
//!
//! A pool of points starts unlabelled except for one point of each class. Each round a logistic regression is fitted
//! to the labelled points and asks for one more label. Uncertainty sampling asks for the unlabelled point the model is
//! least sure about: the one nearest its boundary. Random sampling, run alongside on the same pool, asks for any
//! unlabelled point. Labels come from the pool's hidden classes: the stand-in for a person answering.

use algoviz::prelude::*;

struct Pool {
    xs: Vec<f64>,
    ys: Vec<f64>,
    labels: Vec<i64>,
}

/// Points scattered around each cluster's centre, each with its cluster's class.
fn make_pool(prng: &mut Prng, clusters: &Json) -> Pool {
    let mut pool = Pool { xs: Vec::new(), ys: Vec::new(), labels: Vec::new() };
    for cluster in clusters.as_array() {
        let count = cluster["count"].as_i64();
        for _ in 0..count {
            let dx = prng.next_gaussian();
            let dy = prng.next_gaussian();
            pool.xs.push(cluster["x"].as_f64() + cluster["spread"].as_f64() * dx);
            pool.ys.push(cluster["y"].as_f64() + cluster["spread"].as_f64() * dy);
            pool.labels.push(cluster["label"].as_i64());
        }
    }
    pool
}

/// Logistic regression by gradient descent from zero: [bias, weight on x, weight on y]. A small penalty on the two
/// weights keeps them finite when the labelled points can be split perfectly.
fn fit(pool: &Pool, chosen: &[usize], steps: i64, rate: f64, penalty: f64) -> Vec<f64> {
    let mut w = vec![0.0, 0.0, 0.0];
    let n = chosen.len() as f64;
    for _ in 0..steps {
        let mut slope = [0.0, 0.0, 0.0];
        for &i in chosen {
            let error = fmath::sigmoid(w[0] + w[1] * pool.xs[i] + w[2] * pool.ys[i]) - pool.labels[i] as f64;
            slope[0] += error;
            slope[1] += error * pool.xs[i];
            slope[2] += error * pool.ys[i];
        }
        w[0] -= rate * slope[0] / n;
        w[1] -= rate * (slope[1] / n + penalty * w[1]);
        w[2] -= rate * (slope[2] / n + penalty * w[2]);
    }
    w
}

/// The percentage of the whole pool the model classifies correctly.
fn accuracy(w: &[f64], pool: &Pool) -> i64 {
    let mut right = 0;
    for k in 0..pool.xs.len() {
        if (w[0] + w[1] * pool.xs[k] + w[2] * pool.ys[k] >= 0.0) == (pool.labels[k] == 1) {
            right += 1;
        }
    }
    100 * right / pool.xs.len() as i64
}

/// Where the line bias + a·x + b·y = 0 crosses the edges of the plane: the first two crossings found.
fn boundary(w: &[f64], plane: &TracedPlane) -> Vec<(f64, f64)> {
    let mut ends = Vec::new();
    if w[2] != 0.0 {
        for x in [plane.x_min(), plane.x_max()] {
            let y = -(w[0] + w[1] * x) / w[2];
            if plane.y_min() <= y && y <= plane.y_max() {
                ends.push((x, y));
            }
        }
    }
    if w[1] != 0.0 {
        for y in [plane.y_min(), plane.y_max()] {
            let x = -(w[0] + w[2] * y) / w[1];
            if plane.x_min() < x && x < plane.x_max() {
                ends.push((x, y));
            }
        }
    }
    ends.truncate(2);
    ends
}

/// The unlabelled point closest to the boundary: the smallest |bias + a·x + b·y| (the first on a tie).
fn most_uncertain(w: &[f64], pool: &Pool, labelled: &[bool]) -> usize {
    let mut best: Option<usize> = None;
    let mut best_margin = 0.0;
    for k in 0..pool.xs.len() {
        if labelled[k] {
            continue;
        }
        let mut margin = w[0] + w[1] * pool.xs[k] + w[2] * pool.ys[k];
        margin = if margin >= 0.0 { margin } else { -margin };
        if best.is_none() || margin < best_margin {
            best = Some(k);
            best_margin = margin;
        }
    }
    best.unwrap()
}

/// An unlabelled point chosen at random.
fn any_unlabelled(prng: &mut Prng, labelled: &[bool]) -> usize {
    let left: Vec<usize> = (0..labelled.len()).filter(|&k| !labelled[k]).collect();
    left[prng.next_int(left.len())]
}

fn first_of(labels: &[i64], label: i64) -> usize {
    labels.iter().position(|&l| l == label).unwrap_or(labels.len())
}

pub fn run(input: &Json, t: &Tracer) {
    let mut prng = Prng::new(input["seed"].as_u64());
    let pool = make_pool(&mut prng, &input["clusters"]);
    let steps = input["steps"].as_i64();
    let rate = input["rate"].as_f64();
    let penalty = input["penalty"].as_f64();
    let queries = input["queries"].as_i64();
    let size = pool.xs.len();
    t.legend("done", "Asked by uncertainty sampling");
    t.legend("frontier", "Asked by random sampling");

    let mut plane = t.plane("pool", &input["plane"]);
    for k in 0..size {
        plane.add(pool.xs[k], pool.ys[k]);
    }
    let chart = t.plot_with(
        "accuracy on the pool",
        &["uncertainty", "random"],
        "labels",
        "accuracy %",
        &PlotOptions { y_range: Some((0.0, 100.0)), ..Default::default() },
    );
    let all: Vec<usize> = (0..size).collect();
    let everything = fit(&pool, &all, steps, rate, penalty);
    let best = accuracy(&everything, &pool);
    chart.reference("every label", best);

    // Both strategies start from the same two labels: the first point of each class.
    let first = [first_of(&pool.labels, 0), first_of(&pool.labels, 1)];
    let mut asked = [first.to_vec(), first.to_vec()];
    let mut labelled = vec![vec![false; size]; 2];
    for &k in &first {
        labelled[0][k] = true;
        labelled[1][k] = true;
        plane.group(k, pool.labels[k]);
        plane.mark(k, "done");
    }
    let names = ["uncertainty", "random"];
    let mut reached = [0usize, 0]; // how many labels each strategy needed to come within 2 points of the every-label model
    t.note(
        "One labelled point of each class to start. Each round both strategies fit a logistic regression and ask \
         for one more label",
    );
    for round in 0..=queries {
        for s in 0..2 {
            let w = fit(&pool, &asked[s], steps, rate, penalty);
            plane.path(
                &format!("{} boundary", names[s]),
                &boundary(&w, &plane),
                false,
                if s == 0 { "path" } else { "frontier" },
            );
            let score = accuracy(&w, &pool);
            let count = asked[s].len();
            chart.add(names[s], count, score);
            if reached[s] == 0 && score >= best - 2 {
                reached[s] = count;
            }
            if round == queries {
                continue;
            }
            let i =
                if s == 0 { most_uncertain(&w, &pool, &labelled[s]) } else { any_unlabelled(&mut prng, &labelled[s]) };
            labelled[s][i] = true;
            asked[s].push(i);
            plane.group(i, pool.labels[i]);
            if s == 0 || !labelled[0][i] {
                plane.mark(i, if s == 0 { "done" } else { "frontier" });
            }
        }
        t.set("labels", asked[0].len());
    }

    let every = format!("the model given every label ({best}%)");
    if reached[0] > 0 && reached[1] > 0 {
        t.note(format!(
            "Within 2 points of {every}: uncertainty sampling after {} labels, random sampling after {}",
            reached[0], reached[1]
        ));
    } else if reached[1] > 0 {
        t.note(format!(
            "Random sampling comes within 2 points of {every} after {} labels; uncertainty sampling never does. Asking \
             only near its own boundary, it never learns what it does not know",
            reached[1]
        ));
    } else if reached[0] > 0 {
        t.note(format!(
            "Uncertainty sampling comes within 2 points of {every} after {} labels; random sampling never does",
            reached[0]
        ));
    } else {
        t.note(format!("Neither strategy comes within 2 points of {every} in {} labels", asked[0].len()));
    }
}
