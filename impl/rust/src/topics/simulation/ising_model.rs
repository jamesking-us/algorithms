//! The Ising model: a lattice of spins, up or down, that prefer to agree with their neighbours, shaken by heat.
//!
//! Each spin s is +1 or -1 and the energy is E = -(sum of s_i * s_j over neighbouring pairs), so agreeing
//! neighbours lower it. The lattice wraps round at the edges. The Metropolis algorithm samples the states a magnet
//! at temperature T visits: pick a random spin and work out the change dE that flipping it would make. Flip it if
//! dE <= 0; otherwise flip it only with probability exp(-dE / T). Cold lattices settle into large domains that all
//! point one way; hot ones stay a random mess. One sweep is as many attempts as there are spins.

use algoviz::prelude::*;

type Spins = Vec<Vec<i64>>;

/// The mark of a spin: up or down.
fn state(spin: i64) -> &'static str {
    if spin == 1 { "frontier" } else { "visited" }
}

/// The sum of the four neighbouring spins; the lattice wraps round at the edges.
fn neighbour_sum(spins: &Spins, r: usize, c: usize) -> i64 {
    let n = spins.len();
    spins[(r + n - 1) % n][c] + spins[r][(c + 1) % n] + spins[(r + 1) % n][c] + spins[r][(c + n - 1) % n]
}

/// -(sum of s_i * s_j over neighbouring pairs), each pair counted once: to the right and below.
fn energy(spins: &Spins) -> i64 {
    let n = spins.len();
    let mut total = 0;
    for r in 0..n {
        for c in 0..n {
            total -= spins[r][c] * (spins[r][(c + 1) % n] + spins[(r + 1) % n][c]);
        }
    }
    total
}

/// One Metropolis step. Returns the spin tried, the energy change of flipping it and whether it flipped.
fn attempt(spins: &mut Spins, temperature: f64, prng: &mut Prng) -> (usize, usize, i64, bool) {
    let n = spins.len();
    let r = prng.next_int(n);
    let c = prng.next_int(n);
    let delta = 2 * spins[r][c] * neighbour_sum(spins, r, c);
    let flip = delta <= 0 || prng.next_double() < fmath::exp(-delta as f64 / temperature);
    if flip {
        spins[r][c] = -spins[r][c];
    }
    (r, c, delta, flip)
}

/// Run `sweeps` sweeps. The first `detailed` attempts are shown one by one; after that the lattice is redrawn
/// once at the end of every sweep.
#[allow(clippy::too_many_arguments)]
fn metropolis(
    lattice: &TracedGrid,
    chart: &TracedPlot,
    t: &Tracer,
    spins: &mut Spins,
    temperature: f64,
    sweeps: i64,
    detailed: i64,
    prng: &mut Prng,
) {
    let n = spins.len();
    let mut e = energy(spins);
    let mut m = 0;
    for row in spins.iter() {
        for &spin in row {
            m += spin;
        }
    }
    let mut shown = spins.clone(); // the lattice as last drawn
    t.set("energy", e);
    t.set("magnetisation", m);
    chart.add("energy", 0, e as f64 / (n * n) as f64);
    chart.add("magnetisation", 0, m as f64 / (n * n) as f64);
    for sweep in 1..=sweeps {
        for k in 0..(n * n) as i64 {
            let step = (sweep - 1) * (n * n) as i64 + k;
            if step == detailed {
                t.note(format!("From here on the lattice is redrawn once per sweep of {} attempts.", n * n));
            }
            if step >= detailed {
                t.pause();
            }
            let (r, c, delta, flip) = attempt(spins, temperature, prng);
            lattice.mark(r, c, "active");
            if flip {
                e += delta;
                m += 2 * spins[r][c];
                t.set("energy", e);
            }
            lattice.mark(r, c, state(spins[r][c]));
            if step < detailed {
                shown[r][c] = spins[r][c];
            }
        }
        t.resume();
        for r in 0..n {
            for c in 0..n {
                if shown[r][c] != spins[r][c] {
                    shown[r][c] = spins[r][c];
                    lattice.mark(r, c, state(spins[r][c]));
                }
            }
        }
        t.set("sweep", sweep);
        t.set("energy", e);
        t.set("magnetisation", m);
        chart.add("energy", sweep, e as f64 / (n * n) as f64);
        chart.add("magnetisation", sweep, m as f64 / (n * n) as f64);
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Spin up");
    t.legend("visited", "Spin down");
    t.legend("active", "Trying to flip");
    let n = input["size"].as_usize();
    let mut prng = Prng::new(input["seed"].as_i64() as u64);
    let mut spins: Spins = vec![vec![1; n]; n];
    if input["start"].as_str() == "random" {
        for row in spins.iter_mut() {
            for spin in row.iter_mut() {
                *spin = 1 - 2 * prng.next_int(2i64);
            }
        }
    }
    let mut cells = Vec::new();
    for _ in 0..n {
        cells.push(Json::from(".".repeat(n)));
    }
    let lattice = t.grid("lattice", &Json::object(vec![("cells", Json::Array(cells))]));
    for r in 0..n {
        for c in 0..n {
            lattice.mark(r, c, state(spins[r][c]));
        }
    }
    let chart = t.plot("measurements", &["energy", "magnetisation"], "sweep", "per spin");
    let temperature = input["temperature"].as_f64();
    t.set("T", temperature);
    metropolis(
        &lattice,
        &chart,
        t,
        &mut spins,
        temperature,
        input["sweeps"].as_i64(),
        input["detailed"].as_i64(),
        &mut prng,
    );
}
