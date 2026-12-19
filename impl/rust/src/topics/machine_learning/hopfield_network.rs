//! Hopfield network: store a few binary pictures in the weights between every pair of units, then recall one from a damaged copy.
//!
//! Each unit is +1 or -1. Hebbian storage sets the weight between units i and j to the sum, over the stored
//! patterns, of x_i * x_j: units that agree in the patterns excite each other, units that disagree inhibit
//! each other. (Textbooks often divide by the number of units; that changes no sign, so no decision.)
//! Recall updates one unit at a time, in a random order: the unit takes the sign of its input, the weighted
//! sum of all the others. Each such update can only lower the energy E = -1/2 * sum of w_ij * s_i * s_j, so
//! the state slides downhill until no unit wants to change.

use algoviz::prelude::*;

type Units = Vec<i64>;
type Weights = Vec<Vec<i64>>;

/// On, off.
fn state_of(unit: i64) -> &'static str {
    if unit == 1 { "frontier" } else { "visited" }
}

/// Hebbian learning: w_ij is the sum over the patterns of x_i * x_j, and no unit connects to itself.
fn store(patterns: &[Units]) -> Weights {
    let units = patterns[0].len();
    let mut weights = vec![vec![0; units]; units];
    for i in 0..units {
        for j in 0..units {
            if i != j {
                let mut total = 0;
                for pattern in patterns {
                    total += pattern[i] * pattern[j];
                }
                weights[i][j] = total;
            }
        }
    }
    weights
}

/// The input to unit i: the weighted sum of every other unit's state.
fn field(weights: &Weights, state: &Units, i: usize) -> i64 {
    let mut total = 0;
    for j in 0..state.len() {
        total += weights[i][j] * state[j];
    }
    total
}

/// E = -1/2 * sum over i and j of w_ij * s_i * s_j. Stored patterns sit at the bottom of valleys.
fn energy(weights: &Weights, state: &Units) -> i64 {
    let mut total = 0;
    for i in 0..state.len() {
        total += state[i] * field(weights, state, i);
    }
    -total / 2 // the sum counts every pair twice, so it is even
}

/// Update units one at a time until a whole sweep changes nothing. Returns the number of sweeps made.
fn recall(
    weights: &Weights,
    state: &mut Units,
    picture: &TracedGrid,
    chart: &TracedPlot,
    t: &Tracer,
    max_sweeps: i64,
    prng: &mut Prng,
) -> i64 {
    let units = state.len();
    let cols = picture.cols();
    let mut updates = 0;
    for sweep in 1..=max_sweeps {
        t.set("sweep", sweep);
        let mut order: Vec<usize> = (0..units).collect();
        prng.shuffle(&mut order); // asynchronous: a fresh random order every sweep
        let mut flips = 0;
        for i in order {
            picture.get(i / cols, i % cols);
            let h = field(weights, state, i);
            let mut wanted = state[i];
            if h > 0 {
                wanted = 1;
            } else if h < 0 {
                wanted = -1; // an input of exactly 0 leaves the unit as it is
            }
            updates += 1;
            if wanted != state[i] {
                state[i] = wanted;
                picture.mark(i / cols, i % cols, state_of(wanted));
                flips += 1;
                chart.add("energy", updates, energy(weights, state));
            }
        }
        t.set("flips", flips);
        if flips == 0 {
            t.note("A whole sweep changed nothing: the state is a minimum of the energy");
            return sweep;
        }
    }
    max_sweeps
}

/// A picture of '#' (on, +1) and '.' (off, -1), read row by row.
fn to_units(rows: &Json) -> Units {
    let mut units = Vec::new();
    for row in rows.as_array() {
        for ch in row.as_str().bytes() {
            units.push(if ch == b'#' { 1 } else { -1 });
        }
    }
    units
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "On (+1)");
    t.legend("visited", "Off (-1)");
    let patterns: Vec<Units> = input["patterns"].as_array().iter().map(to_units).collect();
    let rows = input["start"].len();
    let cols = input["start"][0].as_str().len();
    let blank = Json::object(vec![("cells", Json::from(vec![".".repeat(cols); rows]))]);
    for (p, pattern) in patterns.iter().enumerate() {
        let shown = t.grid(&format!("pattern {}", p + 1), &blank);
        for i in 0..rows * cols {
            if pattern[i] == 1 {
                shown.mark(i / cols, i % cols, state_of(1));
            }
        }
    }
    let weights = store(&patterns);
    t.note(format!("Stored {} patterns: each weight is the sum of x_i * x_j over them", patterns.len()));

    let mut state = to_units(&input["start"]);
    let picture = t.grid("state", &blank);
    for i in 0..rows * cols {
        picture.mark(i / cols, i % cols, state_of(state[i]));
    }
    let chart = t.plot("energy", &["energy"], "update", "energy");
    chart.add("energy", 0, energy(&weights, &state));
    let mut prng = Prng::new(input["seed"].as_u64());
    recall(&weights, &mut state, &picture, &chart, t, input["max_sweeps"].as_i64(), &mut prng);

    // Which stored pattern, if any, came back? A pattern's negative is a minimum too.
    let units = state.len() as i64;
    for (p, pattern) in patterns.iter().enumerate() {
        let mut overlap = 0;
        for (i, &s) in state.iter().enumerate() {
            overlap += s * pattern[i];
        }
        t.set(format!("overlap {}", p + 1), overlap);
        if overlap == units {
            t.note(format!("Recalled pattern {} exactly", p + 1));
        } else if overlap == -units {
            t.note(format!(
                "Recalled the negative of pattern {}: flipping every unit leaves the energy unchanged",
                p + 1
            ));
        }
    }
}
