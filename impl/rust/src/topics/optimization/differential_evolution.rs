//! Differential evolution (DE/rand/1/bin): move a population downhill by the differences between members.

use algoviz::prelude::*;

/// A surface. With dx and dy measured from (cx, cy),
/// f = a·dx² + b·dy² + ripple·(2 − cos(frequency·dx) − cos(frequency·dy)).
/// It is a bowl with its lowest point, 0, at (cx, cy); a positive ripple adds a grid of dips to it.
struct Surface {
    cx: f64,
    cy: f64,
    a: f64,
    b: f64,
    ripple: f64,
    frequency: f64,
}

/// The function to minimise. Lower is better.
fn value(surface: &Surface, x: f64, y: f64) -> f64 {
    let dx = x - surface.cx;
    let dy = y - surface.cy;
    let bowl = surface.a * dx * dx + surface.b * dy * dy;
    let dips = 2.0 - fmath::cos(surface.frequency * dx) - fmath::cos(surface.frequency * dy);
    bowl + surface.ripple * dips
}

/// Three different members of the population, none of them the target.
fn pick_donors(prng: &mut Prng, size: usize, target: usize) -> [usize; 3] {
    let mut donors = Vec::new();
    while donors.len() < 3 {
        let candidate = prng.next_int(size);
        if candidate != target && !donors.contains(&candidate) {
            donors.push(candidate);
        }
    }
    [donors[0], donors[1], donors[2]]
}

/// The index of the smallest value; the earliest one if several are equal.
fn lowest(values: &[f64]) -> usize {
    let mut best = 0;
    for i in 1..values.len() {
        if values[i] < values[best] {
            best = i;
        }
    }
    best
}

/// Add this generation's best and mean value to the chart.
fn record(chart: &TracedPlot, t: &Tracer, generation: i64, values: &[f64]) {
    let mut total = 0.0;
    for &v in values {
        total += v;
    }
    let best = values[lowest(values)];
    chart.add("best", generation, best);
    chart.add("mean", generation, total / values.len() as f64);
    t.set("best value", best);
}

/// How the population evolves.
struct Evolution {
    size: usize,
    generations: i64,
    weight: f64,
    crossover: f64,
    detailed: i64,
}

/// Return the best position found. The population needs at least four members.
///
/// A member that is replaced moves at once, so later trials in the same generation already use it.
/// The first `detailed` generations are traced step by step; after that only the moves are.
fn differential_evolution(
    plane: &mut TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
    surface: &Surface,
    evolution: &Evolution,
    prng: &mut Prng,
) -> (f64, f64) {
    let Evolution { size, generations, weight, crossover, detailed } = *evolution;
    let mut members = Vec::new();
    let mut values = Vec::new();
    for _ in 0..size {
        let x = plane.x_min() + prng.next_double() * (plane.x_max() - plane.x_min());
        let y = plane.y_min() + prng.next_double() * (plane.y_max() - plane.y_min());
        let member = plane.add(x, y);
        plane.probe(member);
        members.push(member);
        values.push(value(surface, x, y));
    }
    record(chart, t, 0, &values);

    for generation in 1..=generations {
        t.set("generation", generation);
        for target in 0..size {
            if generation > detailed {
                t.pause(); // the steps below still happen, but are no longer recorded
            }
            plane.mark(members[target], "active");
            let [base, first, second] = pick_donors(prng, size, target);

            // Mutation: start from one donor and add a scaled copy of the step between the other two.
            let base_x = plane.x(members[base]);
            let base_y = plane.y(members[base]);
            let first_x = plane.x(members[first]);
            let first_y = plane.y(members[first]);
            let second_x = plane.x(members[second]);
            let second_y = plane.y(members[second]);
            let mutant_x = base_x + weight * (first_x - second_x);
            let mutant_y = base_y + weight * (first_y - second_y);
            plane.path("difference", &[(second_x, second_y), (first_x, first_y)], false, None);
            plane.path("mutation", &[(base_x, base_y), (mutant_x, mutant_y)], false, "active");

            // Crossover: the trial takes each coordinate from the mutant with probability
            // `crossover`, and otherwise from the target. One coordinate, chosen at random,
            // always comes from the mutant, so the trial is never a copy of the target.
            let forced = prng.next_int(2);
            let chance_x = prng.next_double();
            let chance_y = prng.next_double();
            let mut trial_x = if forced == 0 || chance_x < crossover { mutant_x } else { plane.x(members[target]) };
            let mut trial_y = if forced == 1 || chance_y < crossover { mutant_y } else { plane.y(members[target]) };
            // A trial that would leave the map is held at its edge.
            trial_x = trial_x.max(plane.x_min()).min(plane.x_max());
            trial_y = trial_y.max(plane.y_min()).min(plane.y_max());
            let trial = plane.add_with(trial_x, trial_y, "trial", "dot");
            plane.probe(trial);
            let trial_value = value(surface, trial_x, trial_y);
            plane.remove(trial);
            plane.mark(members[target], "idle");
            t.resume();

            // Selection: the target moves to the trial's position if that is at least as good.
            if trial_value <= values[target] {
                plane.move_to(members[target], trial_x, trial_y);
                values[target] = trial_value;
            }
        }

        if generation == detailed.min(generations) {
            plane.path("difference", &[], false, None);
            plane.path("mutation", &[], false, None);
            if generations > detailed {
                t.note("Later generations repeat these steps. From here on only the members that move are shown");
            }
        }
        record(chart, t, generation, &values);
    }

    let best = lowest(&values);
    plane.mark(members[best], "path");
    (plane.x(members[best]), plane.y(members[best]))
}

pub fn run(input: &Json, t: &Tracer) {
    let shape = &input["surface"];
    let surface = Surface {
        cx: shape[0].as_f64(),
        cy: shape[1].as_f64(),
        a: shape[2].as_f64(),
        b: shape[3].as_f64(),
        ripple: shape[4].as_f64(),
        frequency: shape[5].as_f64(),
    };
    let mut plane = t.plane("landscape", &input["plane"]);
    plane.set_field(41, 41, |x, y| value(&surface, x, y), false);
    t.note("Lower is better: the population is looking for the lowest ground");
    let chart = t.plot("value", &["best", "mean"], "generation", "value");
    let mut prng = Prng::new(input["seed"].as_u64());
    let evolution = Evolution {
        size: input["population"].as_usize(),
        generations: input["generations"].as_i64(),
        weight: input["weight"].as_f64(),
        crossover: input["crossover"].as_f64(),
        detailed: input["detailed_generations"].as_i64(),
    };
    differential_evolution(&mut plane, &chart, t, &surface, &evolution, &mut prng);
}
