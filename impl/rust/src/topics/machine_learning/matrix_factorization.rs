//! Matrix factorization: learn a few numbers per user and per item whose products reproduce the known ratings, then use them to fill the gaps.
//!
//! Each user u gets a vector p_u and each item i a vector q_i, both of length k. The predicted rating is the dot
//! product p_u . q_i. Stochastic gradient descent visits the known ratings one at a time, in a random order
//! each epoch, and nudges both vectors to shrink the error e = r - p_u . q_i, with a small penalty on their size
//! so that they do not grow to fit noise:
//!
//!     p_u += rate * (e * q_i - penalty * p_u)        q_i += rate * (e * p_u - penalty * q_i)
//!
//! The gaps are never trained on. Their predictions come for free, from vectors shaped by the other ratings.

use algoviz::prelude::*;

struct Rating {
    user: usize,
    item: usize,
    value: f64,
}

struct Cell {
    user: usize,
    item: usize,
}

/// p_u . q_i, untraced.
fn predict(users: &TracedGrid, items: &TracedGrid, u: usize, i: usize) -> f64 {
    let mut total = 0.0;
    for f in 0..users.cols() {
        total += users.real_value(u, f) * items.real_value(i, f);
    }
    total
}

/// One update from one known rating; returns the error before it.
fn sgd_step(
    users: &mut TracedGrid,
    items: &mut TracedGrid,
    u: usize,
    i: usize,
    rating: f64,
    rate: f64,
    penalty: f64,
) -> f64 {
    let error = rating - predict(users, items, u, i);
    for f in 0..users.cols() {
        let p = users.real_value(u, f);
        let q = items.real_value(i, f);
        users.set_real(u, f, p + rate * (error * q - penalty * p));
        items.set_real(i, f, q + rate * (error * p - penalty * q));
    }
    error
}

fn mean_squared_error(users: &TracedGrid, items: &TracedGrid, known: &[Rating]) -> f64 {
    let mut total = 0.0;
    for r in known {
        let e = r.value - predict(users, items, r.user, r.item);
        total += e * e;
    }
    total / known.len() as f64
}

/// Write the prediction into every cell that had no rating.
fn fill_gaps(ratings: &mut TracedGrid, users: &TracedGrid, items: &TracedGrid, gaps: &[Cell]) {
    for g in gaps {
        ratings.set_real(g.user, g.item, predict(users, items, g.user, g.item));
    }
}

/// The three tables training works on.
struct Tables<'a> {
    ratings: &'a mut TracedGrid,
    users: &'a mut TracedGrid,
    items: &'a mut TracedGrid,
}

/// Train on the known ratings for a number of epochs.
///
/// The first epoch is shown in full; after that the error is plotted every epoch, and the tables are brought
/// up to date every `every` epochs and at the end.
#[allow(clippy::too_many_arguments)]
fn factorize(
    tables: Tables,
    chart: &TracedPlot,
    t: &Tracer,
    prng: &mut Prng,
    epochs: i64,
    every: i64,
    rate: f64,
    penalty: f64,
) -> f64 {
    let Tables { ratings, users, items } = tables;
    let mut known = Vec::new();
    let mut gaps = Vec::new();
    for u in 0..ratings.rows() {
        for i in 0..ratings.cols() {
            if ratings.value(u, i) != 0 {
                known.push(Rating { user: u, item: i, value: ratings.real_value(u, i) });
            } else {
                gaps.push(Cell { user: u, item: i });
            }
        }
    }
    for g in &gaps {
        ratings.mark(g.user, g.item, "frontier");
    }
    chart.add("mean squared error", 0, mean_squared_error(users, items, &known));
    let mut order: Vec<usize> = (0..known.len()).collect();
    for epoch in 1..=epochs {
        if epoch > 1 {
            t.pause();
        }
        prng.shuffle(&mut order);
        for &k in &order {
            let r = &known[k];
            let rating = ratings.get_real(r.user, r.item);
            sgd_step(users, items, r.user, r.item, rating, rate, penalty);
        }
        t.resume();
        let error = mean_squared_error(users, items, &known);
        chart.add("mean squared error", epoch, error);
        if epoch > 1 && epoch % every != 0 && epoch != epochs {
            continue;
        }
        if epoch > 1 {
            // The tables were not shown changing while recording was paused.
            for u in 0..users.rows() {
                for f in 0..users.cols() {
                    let value = users.real_value(u, f);
                    users.set_real(u, f, value);
                }
            }
            for i in 0..items.rows() {
                for f in 0..items.cols() {
                    let value = items.real_value(i, f);
                    items.set_real(i, f, value);
                }
            }
        }
        t.set("epoch", epoch);
        t.set("mean squared error", error);
        fill_gaps(ratings, users, items, &gaps);
        if epoch == 1 && epochs > 1 {
            t.note(format!("Skipping ahead: the tables are shown again every {every} epochs"));
        }
    }
    mean_squared_error(users, items, &known)
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Predicted");
    let names = &input["users"];
    let titles = &input["items"];
    let k = input["factors"].as_usize();
    let mut ratings = t.grid(
        "ratings",
        &Json::object(vec![
            ("values", input["ratings"].clone()),
            ("row_labels", names.clone()),
            ("col_labels", titles.clone()),
        ]),
    );
    let factor_labels: Vec<String> = (0..k).map(|f| format!("f{}", f + 1)).collect();
    let mut prng = Prng::new(input["seed"].as_u64());
    // Small random starting vectors, users first, then items.
    let mut user_start = Vec::new();
    let mut item_start = Vec::new();
    let rows = names.len() + titles.len();
    for r in 0..rows {
        let mut row = Vec::new();
        for _ in 0..k {
            let value = 0.1 + 0.4 * prng.next_double();
            row.push(value);
        }
        if r < names.len() {
            user_start.push(Json::from(row));
        } else {
            item_start.push(Json::from(row));
        }
    }
    let mut users = t.grid(
        "users",
        &Json::object(vec![
            ("values", Json::Array(user_start)),
            ("row_labels", names.clone()),
            ("col_labels", Json::from(&factor_labels)),
        ]),
    );
    let mut items = t.grid(
        "items",
        &Json::object(vec![
            ("values", Json::Array(item_start)),
            ("row_labels", titles.clone()),
            ("col_labels", Json::from(&factor_labels)),
        ]),
    );
    let chart = t.plot("training", &["mean squared error"], "epoch", "mean squared error");
    factorize(
        Tables { ratings: &mut ratings, users: &mut users, items: &mut items },
        &chart,
        t,
        &mut prng,
        input["epochs"].as_i64(),
        input["every"].as_i64(),
        input["rate"].as_f64(),
        input["penalty"].as_f64(),
    );
}
