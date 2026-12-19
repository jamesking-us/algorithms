//! Simulated annealing: a random walk that always accepts a rise and, while it is hot, often accepts a drop.

use algoviz::prelude::*;

struct Hill {
    cx: f64,
    cy: f64,
    tall: f64,
    wide: f64,
}

/// The landscape: a sum of smooth hills. This is what the walker tries to raise.
fn height(hills: &[Hill], x: f64, y: f64) -> f64 {
    let mut total = 0.0;
    for hill in hills {
        let dx = x - hill.cx;
        let dy = y - hill.cy;
        total += hill.tall * fmath::exp(-(dx * dx + dy * dy) / (2.0 * hill.wide * hill.wide));
    }
    total
}

/// How the walk is tuned.
struct Schedule {
    spread: f64,
    temperature: f64,
    cooling: f64,
    steps: i64,
}

/// Walk for `steps` proposals, cooling after each one. Return the highest position visited.
fn simulated_annealing(
    plane: &mut TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
    hills: &[Hill],
    start: (f64, f64),
    schedule: &Schedule,
    prng: &mut Prng,
) -> (f64, f64) {
    let (mut x, mut y) = start;
    let mut temperature = schedule.temperature;
    let mut here = height(hills, x, y);
    let walker = plane.add_with(x, y, "walker", "dot");
    plane.probe(walker);
    plane.path("trail", &[(x, y)], false, None);
    let mut best_x = x;
    let mut best_y = y;
    let mut best_height = here;
    t.set("best height", best_height);
    chart.add("height", 0, here);
    chart.add("heat", 0, temperature);
    let mut drops = 0;

    for step in 1..=schedule.steps {
        // Propose a random position near the walker, kept on the map.
        let new_x = (x + prng.next_gaussian() * schedule.spread).max(plane.x_min()).min(plane.x_max());
        let new_y = (y + prng.next_gaussian() * schedule.spread).max(plane.y_min()).min(plane.y_max());
        let proposal = plane.add_with(new_x, new_y, "proposal", "dot");
        plane.probe(proposal);
        let there = height(hills, new_x, new_y);

        // A rise is always accepted. A drop is accepted with a probability that shrinks
        // as the drop gets deeper and as the temperature falls.
        let mut accepted = there >= here;
        if !accepted && prng.next_double() < fmath::exp(-(here - there) / temperature) {
            accepted = true;
            drops += 1;
            t.set("drops accepted", drops);
        }
        if accepted {
            x = new_x;
            y = new_y;
            here = there;
            plane.move_to(walker, x, y);
            plane.extend("trail", x, y);
        } else {
            plane.mark(proposal, "rejected");
        }
        plane.remove(proposal);

        if here > best_height {
            best_x = x;
            best_y = y;
            best_height = here;
            t.set("best height", best_height);
        }
        temperature *= schedule.cooling;
        chart.add("height", step, here);
        chart.add("heat", step, temperature);
    }

    // The answer is the best position seen, which need not be where the walker stopped.
    if here < best_height {
        t.note("Return to the best position seen");
        plane.move_to(walker, best_x, best_y);
    }
    plane.mark(walker, "path");
    (best_x, best_y)
}

pub fn run(input: &Json, t: &Tracer) {
    let hills: Vec<Hill> = input["hills"]
        .as_array()
        .iter()
        .map(|hill| Hill { cx: hill[0].as_f64(), cy: hill[1].as_f64(), tall: hill[2].as_f64(), wide: hill[3].as_f64() })
        .collect();
    let mut plane = t.plane("landscape", &input["plane"]);
    plane.set_field(33, 33, |x, y| height(&hills, x, y), true);
    let chart = t.plot("progress", &["height", "heat"], "step", None);
    let mut prng = Prng::new(input["seed"].as_u64());
    let schedule = Schedule {
        spread: input["spread"].as_f64(),
        temperature: input["temperature"].as_f64(),
        cooling: input["cooling"].as_f64(),
        steps: input["steps"].as_i64(),
    };
    let start = (input["start"][0].as_f64(), input["start"][1].as_f64());
    simulated_annealing(&mut plane, &chart, t, &hills, start, &schedule, &mut prng);
}
