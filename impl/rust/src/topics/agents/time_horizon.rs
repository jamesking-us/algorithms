//! Time horizon: every task has a length (how long it takes a skilled person, in minutes) and an outcome
//! (the system passed or failed). Fit a logistic curve of success against the logarithm of the length by
//! gradient descent, and read off the length at which the curve crosses 50 percent: the system's 50% time
//! horizon.

use algoviz::prelude::*;
use std::f64::consts::LN_2;

const EPOCHS: i64 = 300;
const RATE: f64 = 0.5;
const STATE: [&str; 2] = ["target", "frontier"]; // how the first and the second system's curves are drawn

struct Fit {
    centre: f64,
    bias: f64,
    slope: f64,
}

/// The length on a log scale: log2 of the minutes, so one unit is a doubling.
fn doublings(minutes: f64) -> f64 {
    fmath::log(minutes) / LN_2
}

/// The average of -log(probability the curve gave to what happened).
fn log_loss(xs: &[f64], passed: &[i64], centre: f64, bias: f64, slope: f64) -> f64 {
    let mut total = 0.0;
    for (i, &x) in xs.iter().enumerate() {
        let z = bias + slope * (x - centre);
        let margin = if passed[i] == 1 { z } else { -z };
        total += fmath::log(1.0 + fmath::exp(-margin));
    }
    total / xs.len() as f64
}

/// The fitted probability of success, sampled across the plane.
fn curve(plane: &TracedPlane, centre: f64, bias: f64, slope: f64) -> Vec<(f64, f64)> {
    let mut points = Vec::new();
    for k in 0..33 {
        let x = plane.x_min() + (plane.x_max() - plane.x_min()) * k as f64 / 32.0;
        points.push((x, fmath::sigmoid(bias + slope * (x - centre))));
    }
    points
}

/// Gradient descent on the log loss of p(pass) = sigmoid(bias + slope * (x - centre)), where x is the log
/// length and centre is the mean of the xs. Return centre, bias and slope.
fn fit(name: &str, state: &str, xs: &[f64], passed: &[i64], plane: &TracedPlane, chart: &TracedPlot) -> Fit {
    let n = xs.len() as f64;
    let mut centre = 0.0;
    for &x in xs {
        centre += x;
    }
    centre /= n;
    let mut bias = 0.0;
    let mut slope = 0.0;
    chart.add(name, 0, log_loss(xs, passed, centre, bias, slope));
    for epoch in 1..=EPOCHS {
        let mut grad_bias = 0.0;
        let mut grad_slope = 0.0;
        for (i, &x) in xs.iter().enumerate() {
            let error = fmath::sigmoid(bias + slope * (x - centre)) - passed[i] as f64;
            grad_bias += error;
            grad_slope += error * (x - centre);
        }
        bias -= RATE * grad_bias / n;
        slope -= RATE * grad_slope / n;
        if epoch <= 10 || epoch % 10 == 0 {
            // every early step, then every tenth
            plane.path(name, &curve(plane, centre, bias, slope), false, state);
            chart.add(name, epoch, log_loss(xs, passed, centre, bias, slope));
        }
    }
    Fit { centre, bias, slope }
}

/// The log length at which the fitted curve crosses one half, or nothing if success does not fall with
/// length.
fn horizon(centre: f64, bias: f64, slope: f64) -> Option<f64> {
    if slope >= 0.0 {
        return None;
    }
    Some(centre - bias / slope)
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("tasks", &input["plane"]);
    plane.path("50%", &[(plane.x_min(), 0.5), (plane.x_max(), 0.5)], false, None);
    let systems = &input["systems"];
    let names: Vec<String> = systems.as_array().iter().map(|system| system["name"].as_str().to_string()).collect();
    let chart = t.plot("log loss", &names, "epoch", "log loss");
    for (s, name) in names.iter().enumerate() {
        t.legend(STATE[s], name);
        let mut xs = Vec::new();
        let mut passed = Vec::new();
        for task in systems[s]["tasks"].as_array() {
            let x = doublings(task[0].as_i64() as f64);
            let outcome = task[1].as_i64();
            // Passes sit along the top and fails along the bottom; the second system a little inside.
            let point = plane.add(x, if outcome == 1 { 1.0 - 0.06 * s as f64 } else { 0.06 * s as f64 });
            plane.mark(point, STATE[s]);
            xs.push(x);
            passed.push(outcome);
        }
        let model = fit(name, STATE[s], &xs, &passed, &plane, &chart);
        let crossing = horizon(model.centre, model.bias, model.slope);
        let mut shortest = xs[0];
        let mut longest = xs[0];
        for &x in &xs {
            if x < shortest {
                shortest = x;
            }
            if x > longest {
                longest = x;
            }
        }
        let crossing = match crossing {
            Some(c) if c <= longest + 6.0 && c >= shortest - 6.0 => c,
            _ => {
                t.note(format!(
                    "{name}: the fitted curve does not cross 50% anywhere near these task lengths, so they give no \
                     horizon"
                ));
                continue;
            }
        };
        let minutes = (fmath::exp(crossing * LN_2) + 0.5) as i64;
        if plane.x_min() <= crossing && crossing <= plane.x_max() {
            let marker = plane.add_with(crossing, 0.5, format!("{name}: {minutes} min").as_str(), "diamond");
            plane.mark(marker, STATE[s]);
        }
        t.set(format!("horizon of {name} (minutes)"), minutes);
        let found = format!("{name}: the curve crosses 50% at about {minutes} minutes, ");
        if crossing > longest {
            t.note(format!(
                "{found}beyond the longest task tried. That is an extrapolation: the suite needs longer tasks to pin \
                 it down"
            ));
        } else if crossing < shortest {
            t.note(format!(
                "{found}below the shortest task tried. That is an extrapolation: the suite needs shorter tasks to pin \
                 it down"
            ));
        } else {
            t.note(format!("{found}its 50% time horizon"));
        }
    }
}
