//! The SIR epidemic model, twice: people on a grid who meet four others a day, and the differential equations.
//!
//! Everyone is susceptible (S), infected (I) or recovered (R). On the grid, each day every infected person meets four
//! people, either the neighbours above, right, below and left or four people picked at random from the whole grid,
//! infects each one who is susceptible with probability beta, and then recovers with probability gamma; all changes
//! are worked out from the day before. The basic reproduction number R0 is the number of people one case infects in
//! a population with no immunity: here R0 = 4 * beta / gamma, so beta = R0 * gamma / 4. The equations describe a
//! well-mixed population with the same R0, as fractions of it:
//! S' = -b * S * I, I' = b * S * I - gamma * I, R' = gamma * I, with b = R0 * gamma. They are integrated with RK4.

use algoviz::prelude::*;

const SUSCEPTIBLE: i64 = 0;
const INFECTED: i64 = 1;
const RECOVERED: i64 = 2;
const STEPS: [(i64, i64); 4] = [(-1, 0), (0, 1), (1, 0), (0, -1)]; // above, right, below, left
const SUBSTEPS: i64 = 4; // RK4 steps per day

type People = Vec<Vec<i64>>;
type State = [f64; 3]; // S, I, R

/// The people (r, c) meets today: its neighbours on the grid, or four people anywhere.
fn contacts(n: usize, r: usize, c: usize, mixing: &str, prng: &mut Prng) -> Vec<(usize, usize)> {
    let mut met = Vec::new();
    if mixing == "neighbours" {
        for (dr, dc) in STEPS {
            let nr = r as i64 + dr;
            let nc = c as i64 + dc;
            if nr >= 0 && nr < n as i64 && nc >= 0 && nc < n as i64 {
                met.push((nr as usize, nc as usize));
            }
        }
        return met;
    }
    for _ in 0..4 {
        let cell = prng.next_int(n * n);
        met.push((cell / n, cell % n));
    }
    met
}

/// One day on the grid. `people` is the day before and is only read; returns the new day. Infected people act in
/// reading order: each meets its contacts and infects them, then may recover.
fn spread(grid: &TracedGrid, people: &People, mixing: &str, beta: f64, gamma: f64, prng: &mut Prng) -> People {
    let n = people.len();
    let mut after = people.clone();
    for r in 0..n {
        for c in 0..n {
            if people[r][c] != INFECTED {
                continue;
            }
            for (mr, mc) in contacts(n, r, c, mixing, prng) {
                if after[mr][mc] == SUSCEPTIBLE && prng.next_double() < beta {
                    after[mr][mc] = INFECTED;
                    grid.mark(mr, mc, "path");
                }
            }
            if prng.next_double() < gamma {
                after[r][c] = RECOVERED;
                grid.mark(r, c, "done");
            }
        }
    }
    after
}

/// (S', I', R') for the well-mixed model.
fn derivative(s: f64, i: f64, b: f64, gamma: f64) -> State {
    let infections = b * s * i;
    let recoveries = gamma * i;
    [-infections, infections - recoveries, recoveries]
}

/// One RK4 step of size h.
fn rk4(y: &State, b: f64, gamma: f64, h: f64) -> State {
    let [s, i, r] = *y;
    let [ds1, di1, dr1] = derivative(s, i, b, gamma);
    let [ds2, di2, dr2] = derivative(s + h / 2.0 * ds1, i + h / 2.0 * di1, b, gamma);
    let [ds3, di3, dr3] = derivative(s + h / 2.0 * ds2, i + h / 2.0 * di2, b, gamma);
    let [ds4, di4, dr4] = derivative(s + h * ds3, i + h * di3, b, gamma);
    [
        s + h / 6.0 * (ds1 + 2.0 * ds2 + 2.0 * ds3 + ds4),
        i + h / 6.0 * (di1 + 2.0 * di2 + 2.0 * di3 + di4),
        r + h / 6.0 * (dr1 + 2.0 * dr2 + 2.0 * dr3 + dr4),
    ]
}

fn count(people: &People, state: i64) -> i64 {
    let mut total = 0;
    for row in people {
        for &person in row {
            total += if person == state { 1 } else { 0 };
        }
    }
    total
}

/// Add one day to the chart: the grid's fractions, then the equations'.
fn plot_day(chart: &TracedPlot, day: i64, people: &People, y: &State) {
    let total = (people.len() * people.len()) as f64;
    chart.add("S grid", day, count(people, SUSCEPTIBLE) as f64 / total);
    chart.add("I grid", day, count(people, INFECTED) as f64 / total);
    chart.add("R grid", day, count(people, RECOVERED) as f64 / total);
    chart.add("S model", day, y[0]);
    chart.add("I model", day, y[1]);
    chart.add("R model", day, y[2]);
}

/// Run both models for `days` days, from the same starting fractions. The grid stops when nobody is infected.
#[allow(clippy::too_many_arguments)]
fn epidemic(
    grid: &TracedGrid,
    chart: &TracedPlot,
    t: &Tracer,
    mut people: People,
    mixing: &str,
    r0: f64,
    gamma: f64,
    days: i64,
    prng: &mut Prng,
) -> People {
    let beta = r0 * gamma / 4.0;
    let b = r0 * gamma;
    let total = (people.len() * people.len()) as i64;
    let mut y: State = [
        count(&people, SUSCEPTIBLE) as f64 / total as f64,
        count(&people, INFECTED) as f64 / total as f64,
        count(&people, RECOVERED) as f64 / total as f64,
    ];
    plot_day(chart, 0, &people, &y);
    for day in 1..=days {
        people = spread(grid, &people, mixing, beta, gamma, prng);
        for _ in 0..SUBSTEPS {
            y = rk4(&y, b, gamma, 1.0 / SUBSTEPS as f64);
        }
        t.set("day", day);
        plot_day(chart, day, &people, &y);
        if count(&people, INFECTED) == 0 {
            t.note(format!(
                "Nobody on the grid is infected any more: {} of {} never caught it.",
                count(&people, SUSCEPTIBLE),
                total
            ));
            break;
        }
    }
    people
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("path", "Infected");
    t.legend("done", "Recovered");
    t.legend("visited", "Vaccinated");
    let n = input["size"].as_usize();
    let mut prng = Prng::new(input["seed"].as_i64() as u64);
    let mut lines = Vec::new();
    for _ in 0..n {
        lines.push(Json::from(".".repeat(n)));
    }
    let grid = t.grid("people", &Json::object(vec![("cells", Json::Array(lines))]));
    let mut people: People = vec![vec![SUSCEPTIBLE; n]; n];
    let vaccinated = input["vaccinated"].as_i64();
    for r in 0..n {
        for c in 0..n {
            if prng.next_int(100i64) < vaccinated {
                people[r][c] = RECOVERED;
                grid.mark(r, c, "visited");
            }
        }
    }
    for cell in input["infected"].as_array() {
        let r = cell[0].as_usize();
        let c = cell[1].as_usize();
        people[r][c] = INFECTED;
        grid.mark(r, c, "path");
    }
    let chart = t.plot(
        "epidemic",
        &["S grid", "I grid", "R grid", "S model", "I model", "R model"],
        "day",
        "fraction of people",
    );
    let r0 = input["r0"].as_f64();
    let gamma = input["gamma"].as_f64();
    t.set("R0", r0);
    t.set("beta", r0 * gamma / 4.0);
    t.set("gamma", gamma);
    epidemic(&grid, &chart, t, people, input["mixing"].as_str(), r0, gamma, input["days"].as_i64(), &mut prng);
}
