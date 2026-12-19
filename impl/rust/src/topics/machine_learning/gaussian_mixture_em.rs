//! Gaussian mixture by expectation-maximisation: share each point among bell curves, then refit each curve to its share.

use algoviz::prelude::*;

// The colour of group k on the plane is the colour of state COLOURS[k], so a curve can match its points.
const COLOURS: [&str; 4] = ["tree", "active", "done", "pivot"];
const SAMPLES: i64 = 51;

type Line = Vec<(f64, f64)>;
type Table = Vec<Vec<f64>>;

fn log_two_pi() -> f64 {
    fmath::log(2.0 * fmath::PI)
}

/// A weighted sum of one-dimensional normal distributions.
#[derive(Default)]
struct Mixture {
    means: Vec<f64>,
    variances: Vec<f64>,
    weights: Vec<f64>,
}

impl Mixture {
    /// log(weight_k · N(x | mean_k, variance_k)): the log of component k's share of the density at x.
    fn log_part(&self, k: usize, x: f64) -> f64 {
        let gap = x - self.means[k];
        fmath::log(self.weights[k])
            - 0.5 * log_two_pi()
            - 0.5 * fmath::log(self.variances[k])
            - gap * gap / (2.0 * self.variances[k])
    }

    fn part(&self, k: usize, x: f64) -> f64 {
        fmath::exp(self.log_part(k, x))
    }

    fn count(&self) -> usize {
        self.means.len()
    }
}

/// Component k's weighted density, sampled across the plane. With k = None, the whole mixture.
fn curve(plane: &TracedPlane, mixture: &Mixture, k: Option<usize>) -> Line {
    let mut line = Line::new();
    for s in 0..SAMPLES {
        let x = plane.x_min() + (plane.x_max() - plane.x_min()) * s as f64 / (SAMPLES - 1) as f64;
        let mut y = 0.0;
        if let Some(k) = k {
            y = mixture.part(k, x);
        } else {
            for j in 0..mixture.count() {
                y += mixture.part(j, x);
            }
        }
        line.push((x, y));
    }
    line
}

/// E step: each component's responsibility for each point, and the log-likelihood of the data.
///
/// The responsibility of component k for point i is its share of the density at x_i. The
/// shares are worked out from logarithms, shifted by the largest, so that none underflows.
fn expectation(xs: &[f64], mixture: &Mixture, shares: &mut TracedGrid) -> (Table, f64) {
    let count = mixture.count();
    let mut resp = vec![vec![0.0; xs.len()]; count];
    let mut log_likelihood = 0.0;
    for i in 0..xs.len() {
        let mut logs = Vec::new();
        for k in 0..count {
            logs.push(mixture.log_part(k, xs[i]));
        }
        let mut top = logs[0];
        for &value in &logs[1..] {
            if value > top {
                top = value;
            }
        }
        let mut total = 0.0;
        for k in 0..count {
            resp[k][i] = fmath::exp(logs[k] - top);
            total += resp[k][i];
        }
        for k in 0..count {
            resp[k][i] /= total;
            shares.set_real(k, i, resp[k][i]);
        }
        log_likelihood += top + fmath::log(total);
    }
    (resp, log_likelihood)
}

/// M step: refit every component to the points, each point counted by the component's responsibility for it.
fn maximisation(xs: &[f64], resp: &Table, mixture: &mut Mixture, floor: f64) {
    for k in 0..mixture.count() {
        let mut amount = 0.0;
        let mut weighted_sum = 0.0;
        for i in 0..xs.len() {
            amount += resp[k][i];
            weighted_sum += resp[k][i] * xs[i];
        }
        if amount < 1e-12 {
            continue; // a component that explains nothing keeps its old parameters
        }
        let mean = weighted_sum / amount;
        let mut spread = 0.0;
        for i in 0..xs.len() {
            let gap = xs[i] - mean;
            spread += resp[k][i] * gap * gap;
        }
        mixture.means[k] = mean;
        // A component that shrinks onto one point would have zero variance and infinite density.
        let variance = spread / amount;
        mixture.variances[k] = if variance < floor { floor } else { variance };
        mixture.weights[k] = amount / xs.len() as f64;
    }
}

/// The tables the algorithm fills in as it goes.
struct Views<'a> {
    plane: &'a mut TracedPlane,
    shares: &'a mut TracedGrid,
    parameters: &'a mut TracedGrid,
    chart: &'a TracedPlot,
}

/// Alternate the two steps until the log-likelihood stops rising. Return the last log-likelihood.
///
/// The first `detailed` iterations show every responsibility; after that only the curves and
/// the parameters are shown, and the responsibilities once more at the end.
#[allow(clippy::too_many_arguments)]
fn em(
    views: Views,
    t: &Tracer,
    points: &[usize],
    mixture: &mut Mixture,
    floor: f64,
    iterations: i64,
    tolerance: f64,
    detailed: i64,
) -> f64 {
    let Views { plane, shares, parameters, chart } = views;
    let mut xs = Vec::new();
    for &p in points {
        xs.push(plane.x(p));
    }
    let count = mixture.count();
    let mut centres = Vec::new();
    for k in 0..count {
        plane.path(&format!("component {}", k + 1), &curve(plane, mixture, Some(k)), false, COLOURS[k]);
        let height = mixture.part(k, mixture.means[k]);
        centres.push(plane.add_with(mixture.means[k], height, format!("mean {}", k + 1).as_str(), "diamond"));
        plane.group(centres[k], k);
    }
    plane.path("mixture", &curve(plane, mixture, None), false, "frontier");
    let mut owner: Vec<Option<usize>> = vec![None; xs.len()];
    let mut previous = 0.0;
    let mut log_likelihood = 0.0;
    let mut resp: Table = Vec::new();
    let mut skipped = false;
    for iteration in 1..=iterations {
        t.set("iteration", iteration);
        if iteration == detailed + 1 {
            t.note("Skipping ahead: from here on the responsibilities are worked out without being shown");
        }
        if iteration > detailed {
            skipped = true;
            t.pause();
        }
        (resp, log_likelihood) = expectation(&xs, mixture, shares);
        t.resume();
        // Colour each point by the component most responsible for it.
        for i in 0..xs.len() {
            let mut best = 0;
            for k in 1..count {
                if resp[k][i] > resp[best][i] {
                    best = k;
                }
            }
            if owner[i] != Some(best) {
                owner[i] = Some(best);
                plane.group(points[i], best);
            }
        }
        chart.add("log-likelihood", iteration - 1, log_likelihood);
        if iteration > 1 && log_likelihood - previous < tolerance {
            t.note("The log-likelihood rose by less than the tolerance: converged");
            break;
        }
        previous = log_likelihood;

        maximisation(&xs, &resp, mixture, floor);
        for k in 0..count {
            parameters.set_real(0, k, mixture.means[k]);
            parameters.set_real(1, k, mixture.variances[k]);
            parameters.set_real(2, k, mixture.weights[k]);
            plane.path(&format!("component {}", k + 1), &curve(plane, mixture, Some(k)), false, COLOURS[k]);
            let height = mixture.part(k, mixture.means[k]);
            plane.move_to(centres[k], mixture.means[k], height);
        }
        plane.path("mixture", &curve(plane, mixture, None), false, "frontier");
    }
    if skipped {
        for i in 0..xs.len() {
            for k in 0..count {
                shares.set_real(k, i, resp[k][i]);
            }
        }
    }
    log_likelihood
}

pub fn run(input: &Json, t: &Tracer) {
    let mut mixture = Mixture::default();
    for mean in input["means"].as_array() {
        mixture.means.push(mean.as_f64());
    }
    let count = mixture.count();
    for k in 0..count {
        t.legend(COLOURS[k], &format!("Component {}", k + 1));
    }
    t.legend("frontier", "Mixture");
    let mut plane = t.plane("data", &input["plane"]);
    let mut points = Vec::new();
    for x in input["points"].as_array() {
        points.push(plane.add(x.as_f64(), 0.0));
    }
    let names: Vec<String> = (0..count).map(|k| (k + 1).to_string()).collect();
    let columns: Vec<String> = (0..points.len()).map(|i| (i + 1).to_string()).collect();
    let mut shares = t.table("responsibility", &names, &columns);
    let mut parameters = t.table("parameters", &["mean", "variance", "weight"], &names);
    mixture.variances = vec![input["variance"].as_f64(); count];
    mixture.weights = vec![1.0 / count as f64; count];
    for k in 0..count {
        parameters.set_real(0, k, mixture.means[k]);
        parameters.set_real(1, k, mixture.variances[k]);
        parameters.set_real(2, k, mixture.weights[k]);
    }
    let chart = t.plot("likelihood", &["log-likelihood"], "iteration", "log-likelihood");
    em(
        Views { plane: &mut plane, shares: &mut shares, parameters: &mut parameters, chart: &chart },
        t,
        &points,
        &mut mixture,
        input["min_variance"].as_f64(),
        input["iterations"].as_i64(),
        input["tolerance"].as_f64(),
        input["detailed"].as_i64(),
    );
}
