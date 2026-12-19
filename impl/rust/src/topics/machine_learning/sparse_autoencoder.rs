//! Sparse autoencoder: find the features hidden in a layer's activations by learning a wider, sparser code for them.
//!
//! The activations here are made the way `machine-learning/superposition` stores them: five features, rarely on
//! together, each written along its own fixed direction of a plane. The autoencoder sees only the 2-d points. It
//! has more hidden units than the plane has dimensions, f = ReLU(E·x + b), and rebuilds x' = D·f. Training
//! minimises the squared error plus `penalty` times the sum of the units' outputs (an L1 penalty), with every
//! column of D kept one unit long. With the right penalty the columns of D turn to the hidden directions.

use algoviz::prelude::*;

type Vector = [f64; 2];

const RADIUS: f64 = 0.6; // a unit's dot is drawn this far along its direction, inside the ring of feature labels
const MATCH: f64 = 0.99; // a unit within about 8 degrees of a feature's direction (cosine 0.99) has found it

/// Newton's method for the square root: the same steps in every language.
fn square_root(x: f64) -> f64 {
    if x <= 0.0 {
        return 0.0;
    }
    let mut guess = if x > 1.0 { x } else { 1.0 };
    for _ in 0..80 {
        let better = 0.5 * (guess + x / guess);
        if better >= guess {
            break;
        }
        guess = better;
    }
    guess
}

/// A unit vector for each angle, given in degrees.
fn feature_directions(angles: &Json) -> Vec<Vector> {
    angles
        .as_array()
        .iter()
        .map(|degrees| {
            let turn = degrees.as_f64() * fmath::PI / 180.0;
            [fmath::cos(turn), fmath::sin(turn)]
        })
        .collect()
}

/// Each feature is off with probability `sparsity`, otherwise uniform in [0, 1); the point is their weighted sum.
fn make_activations(prng: &mut Prng, count: i64, directions: &[Vector], sparsity: f64) -> Vec<Vector> {
    let mut points = Vec::new();
    for _ in 0..count {
        let mut x = 0.0;
        let mut y = 0.0;
        for direction in directions {
            let value = prng.next_double();
            let keep = prng.next_double();
            if keep >= sparsity {
                x += value * direction[0];
                y += value * direction[1];
            }
        }
        points.push([x, y]);
    }
    points
}

/// `units` hidden ReLU units between two numbers in and two numbers out.
struct Autoencoder {
    decoder: Vec<Vector>, // one direction per unit, kept one unit long
    encoder: Vec<Vector>,
    bias: Vec<f64>,
}

impl Autoencoder {
    fn new(units: usize, prng: &mut Prng) -> Autoencoder {
        let mut decoder = Vec::new();
        for _ in 0..units {
            let x = prng.next_gaussian();
            let y = prng.next_gaussian();
            let length = square_root(x * x + y * y);
            if length > 0.0 {
                decoder.push([x / length, y / length]);
            } else {
                decoder.push([1.0, 0.0]);
            }
        }
        // Each unit starts by reading along the direction it writes.
        let encoder = decoder.clone();
        Autoencoder { decoder, encoder, bias: vec![0.0; units] }
    }

    /// f = ReLU(E·x + b): how strongly each unit fires on this point.
    fn encode(&self, point: &Vector) -> Vec<f64> {
        let mut code = Vec::new();
        for j in 0..self.bias.len() {
            let total = self.bias[j] + self.encoder[j][0] * point[0] + self.encoder[j][1] * point[1];
            code.push(if total > 0.0 { total } else { 0.0 });
        }
        code
    }

    /// x' = D·f: every firing unit adds its direction, scaled by how strongly it fires.
    fn decode(&self, code: &[f64]) -> Vector {
        let mut x = 0.0;
        let mut y = 0.0;
        for j in 0..code.len() {
            x += code[j] * self.decoder[j][0];
            y += code[j] * self.decoder[j][1];
        }
        [x, y]
    }

    /// One step of gradient descent on squared error + penalty · (sum of the code), over all the points.
    fn step(&mut self, points: &[Vector], penalty: f64, rate: f64) {
        let units = self.bias.len();
        let mut encoder_slope = vec![[0.0; 2]; units];
        let mut decoder_slope = vec![[0.0; 2]; units];
        let mut bias_slope = vec![0.0; units];
        for point in points {
            let code = self.encode(point);
            let rebuilt = self.decode(&code);
            let error_x = 2.0 * (rebuilt[0] - point[0]);
            let error_y = 2.0 * (rebuilt[1] - point[1]);
            for j in 0..units {
                if code[j] > 0.0 {
                    decoder_slope[j][0] += error_x * code[j];
                    decoder_slope[j][1] += error_y * code[j];
                    // The penalty pulls every firing unit down by the same amount, however strongly it fires.
                    let back = error_x * self.decoder[j][0] + error_y * self.decoder[j][1] + penalty;
                    encoder_slope[j][0] += back * point[0];
                    encoder_slope[j][1] += back * point[1];
                    bias_slope[j] += back;
                }
            }
        }
        let count = points.len() as f64;
        for j in 0..units {
            self.encoder[j][0] -= rate * encoder_slope[j][0] / count;
            self.encoder[j][1] -= rate * encoder_slope[j][1] / count;
            self.bias[j] -= rate * bias_slope[j] / count;
            let x = self.decoder[j][0] - rate * decoder_slope[j][0] / count;
            let y = self.decoder[j][1] - rate * decoder_slope[j][1] / count;
            // Without this a unit could dodge the penalty by firing weakly and writing with a long direction.
            let length = square_root(x * x + y * y);
            if length > 0.0 {
                self.decoder[j] = [x / length, y / length];
            }
        }
    }
}

/// What the autoencoder does on the points: how well it rebuilds them and how many units it uses.
struct Measures {
    fired: Vec<i64>, // the number of points each unit fires on
    error: f64,      // mean squared distance between a point and its rebuilt copy
    active: f64,     // mean number of units firing on a point
}

impl Measures {
    fn new(model: &Autoencoder, points: &[Vector]) -> Measures {
        let mut fired = vec![0; model.bias.len()];
        let mut total = 0.0;
        let mut firing = 0;
        for point in points {
            let code = model.encode(point);
            let rebuilt = model.decode(&code);
            total +=
                (rebuilt[0] - point[0]) * (rebuilt[0] - point[0]) + (rebuilt[1] - point[1]) * (rebuilt[1] - point[1]);
            for j in 0..fired.len() {
                if code[j] > 0.0 {
                    fired[j] += 1;
                    firing += 1;
                }
            }
        }
        Measures { fired, error: total / points.len() as f64, active: firing as f64 / points.len() as f64 }
    }
}

/// The cosine of the angle between two unit vectors.
fn cosine(a: &Vector, b: &Vector) -> f64 {
    a[0] * b[0] + a[1] * b[1]
}

/// The feature whose direction is closest to this unit's (the largest cosine; the first one on a tie).
fn nearest_feature(direction: &Vector, features: &[Vector]) -> usize {
    let mut best = 0;
    for i in 1..features.len() {
        if cosine(direction, &features[i]) > cosine(direction, &features[best]) {
            best = i;
        }
    }
    best
}

/// A share as a whole percentage, rounded half away from zero.
fn percent(share: f64) -> i64 {
    let scaled = share * 100.0;
    if scaled >= 0.0 { (scaled + 0.5) as i64 } else { -((-scaled + 0.5) as i64) }
}

/// Most of the movement is early: show every `every` epochs for the first ten times, then a tenth as often.
fn is_shown(epoch: i64, every: i64, epochs: i64) -> bool {
    if epoch == epochs {
        return true;
    }
    if epoch <= 10 * every {
        return epoch % every == 0;
    }
    epoch % (10 * every) == 0
}

/// Move each unit's dot to where its direction points now.
fn draw(model: &Autoencoder, plane: &mut TracedPlane, dots: &[usize]) {
    for (j, &dot) in dots.iter().enumerate() {
        plane.move_to(dot, RADIUS * model.decoder[j][0], RADIUS * model.decoder[j][1]);
    }
}

#[derive(Default)]
struct Tally {
    found: i64, // features some living unit points along
    dead: i64,  // units that never fire
}

/// Fill the table of units; return how many features were found and how many units never fire.
#[allow(clippy::too_many_arguments)]
fn report(
    model: &Autoencoder,
    measures: &Measures,
    features: &[Vector],
    names: &[String],
    count: usize,
    table: &mut TracedGrid,
    plane: &TracedPlane,
    dots: &[usize],
) -> Tally {
    let mut found = vec![false; features.len()];
    let mut tally = Tally::default();
    for (j, &dot) in dots.iter().enumerate() {
        let nearest = nearest_feature(&model.decoder[j], features);
        let closeness = cosine(&model.decoder[j], &features[nearest]);
        table.set_text(j, 0, &names[nearest]);
        table.set(j, 1, percent(closeness));
        table.set(j, 2, percent(measures.fired[j] as f64 / count as f64));
        if measures.fired[j] == 0 {
            tally.dead += 1;
            table.mark(j, 2, "target");
            plane.mark(dot, "target");
        } else if closeness >= MATCH {
            found[nearest] = true;
            table.mark(j, 0, "done");
            plane.mark(dot, "done");
        }
    }
    tally.found = found.iter().filter(|&&hit| hit).count() as i64;
    tally
}

pub fn run(input: &Json, t: &Tracer) {
    let names = input["names"].as_string_vec();
    let features = feature_directions(&input["angles"]);
    let units = input["units"].as_usize();
    let penalty = input["penalty"].as_f64();
    let mut prng = Prng::new(input["seed"].as_u64());
    let points = make_activations(&mut prng, input["examples"].as_i64(), &features, input["sparsity"].as_f64());
    let mut model = Autoencoder::new(units, &mut prng);
    t.legend("done", "On a feature's direction");
    t.legend("target", "Dead unit");

    let mut plane = t.plane("directions", &input["plane"]);
    for (i, feature) in features.iter().enumerate() {
        plane.add_with(feature[0], feature[1], names[i].as_str(), "diamond");
        plane.path(&names[i], &[(0.0, 0.0), (feature[0], feature[1])], false, None);
    }
    let mut dots = Vec::new();
    let mut unit_names = Vec::new();
    for j in 0..units {
        unit_names.push(format!("u{}", j + 1));
        dots.push(plane.add_with(
            RADIUS * model.decoder[j][0],
            RADIUS * model.decoder[j][1],
            unit_names[j].as_str(),
            "dot",
        ));
    }
    let error_chart = t.plot("error", &["error"], "epoch", "reconstruction error");
    let active_chart = t.plot("active", &["active"], "epoch", "units firing per point");
    t.set("penalty", penalty);
    t.set("epoch", 0);
    let mut measures = Measures::new(&model, &points);
    error_chart.add("error", 0, measures.error);
    active_chart.add("active", 0, measures.active);

    let epochs = input["epochs"].as_i64();
    let every = input["every"].as_i64();
    let rate = input["rate"].as_f64();
    for epoch in 1..=epochs {
        model.step(&points, penalty, rate);
        if is_shown(epoch, every, epochs) {
            t.set("epoch", epoch);
            draw(&model, &mut plane, &dots);
            measures = Measures::new(&model, &points);
            error_chart.add("error", epoch, measures.error);
            active_chart.add("active", epoch, measures.active);
        }
    }

    let mut table = t.table("units", &unit_names, &["nearest", "cosine %", "fires %"]);
    let tally = report(&model, &measures, &features, &names, points.len(), &mut table, &plane, &dots);
    let count = features.len() as i64;
    let units = units as i64;
    t.set("features found", tally.found);
    t.set("dead units", tally.dead);
    if tally.dead == units {
        t.note("Every unit is dead: none fires on any point, so every point is rebuilt as the origin");
    } else if penalty == 0.0 {
        t.note("With no penalty, nothing asks the code to be sparse and nothing ties a unit to one feature");
    } else if tally.found == count {
        t.note(format!("All {} hidden directions are found, each by a unit of its own", tally.found));
    } else if units < count {
        t.note(format!(
            "{units} units cannot give {count} features a direction each. Features found: {}; the other units sit between features or never fire",
            tally.found
        ));
    } else {
        t.note(format!(
            "{} of {count} hidden directions are found; {} of {units} units are dead",
            tally.found, tally.dead
        ));
    }
}
