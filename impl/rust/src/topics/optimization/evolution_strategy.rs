//! The (1+1) evolution strategy: one parent, one mutated child per generation, and the better survives.
//!
//! The child is the parent plus Gaussian noise of standard deviation sigma, the step size. The
//! step size adapts by the one-fifth success rule: after a success it grows by a factor `grow`,
//! after a failure it shrinks by grow^(1/4). It settles where about one child in five succeeds:
//! long steps while the way ahead is easy, short ones near the minimum.

use algoviz::prelude::*;

const LN10: f64 = std::f64::consts::LN_10;
const RING: i64 = 24; // corners of the polygon drawn for the circle of radius sigma

type Positions = Vec<(f64, f64)>;

/// A surface is [cx, cy, stretch, bend]. With dx = x − cx,
/// f = dx² + stretch·(y − cy − bend·dx²)²: a round bowl when stretch is 1 and bend 0,
/// a long valley bent into a parabola otherwise. Its minimum is 0, at (cx, cy).
struct Surface {
    cx: f64,
    cy: f64,
    stretch: f64,
    bend: f64,
}

/// The function to minimise. Lower is better.
fn value(s: &Surface, x: f64, y: f64) -> f64 {
    let dx = x - s.cx;
    let r = y - s.cy - s.bend * dx * dx;
    dx * dx + s.stretch * r * r
}

fn digits(v: f64) -> f64 {
    fmath::log(v.max(1e-30)) / LN10
}

/// Draw the circle of radius sigma round the parent: most children land within it.
fn show_reach(plane: &TracedPlane, ring: &Positions, x: f64, y: f64, sigma: f64) {
    let circle: Positions = ring.iter().map(|&(c, s)| (x + sigma * c, y + sigma * s)).collect();
    plane.path("step size", &circle, true, "frontier");
}

/// Where the strategy starts and how it runs.
struct Strategy {
    start_x: f64,
    start_y: f64,
    sigma: f64,
    grow: f64,
    generations: i64,
}

/// Run the strategy for a number of generations. Returns the final parent.
fn evolve(
    plane: &mut TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
    s: &Surface,
    strategy: &Strategy,
    prng: &mut Prng,
) -> (f64, f64) {
    let Strategy { start_x, start_y, mut sigma, grow, generations } = *strategy;
    let shrink = fmath::exp(-fmath::log(grow) / 4.0); // grow^(-1/4): four failures undo one success
    let mut ring: Positions = Vec::new();
    for k in 0..RING {
        ring.push((
            fmath::cos(2.0 * fmath::PI * k as f64 / RING as f64),
            fmath::sin(2.0 * fmath::PI * k as f64 / RING as f64),
        ));
    }
    let mut x = start_x;
    let mut y = start_y;
    let mut here = value(s, x, y);
    let parent = plane.add_with(x, y, "parent", "dot");
    plane.path("trail", &[(x, y)], false, "path");
    show_reach(plane, &ring, x, y, sigma);
    chart.add("value", 0, digits(here));
    chart.add("step size", 0, digits(sigma));
    let mut successes = 0;

    for generation in 1..=generations {
        let nx = prng.next_gaussian();
        let cx = x + sigma * nx;
        let ny = prng.next_gaussian();
        let cy = y + sigma * ny;
        let child = plane.add_with(cx, cy, "child", "dot");
        plane.probe(child);
        let there = value(s, cx, cy);
        if there <= here {
            // the child is at least as good: it replaces the parent, and the steps grow
            x = cx;
            y = cy;
            here = there;
            plane.move_to(parent, x, y);
            plane.extend("trail", x, y);
            successes += 1;
            t.set("successes", successes);
            sigma *= grow;
        } else {
            // the parent survives, and the steps shrink
            plane.mark(child, "rejected");
            sigma *= shrink;
        }
        plane.remove(child);
        t.set("sigma", sigma);
        show_reach(plane, &ring, x, y, sigma);
        chart.add("value", generation, digits(here));
        chart.add("step size", generation, digits(sigma));
    }

    plane.mark(parent, "done");
    t.set("success rate", if generations > 0 { successes as f64 / generations as f64 } else { 0.0 });
    (x, y)
}

pub fn run(input: &Json, t: &Tracer) {
    let given = &input["surface"];
    let s =
        Surface { cx: given[0].as_f64(), cy: given[1].as_f64(), stretch: given[2].as_f64(), bend: given[3].as_f64() };
    let mut plane = t.plane("landscape", &input["plane"]);
    plane.set_field(41, 41, |x, y| fmath::log(1.0 + value(&s, x, y)), false);
    t.legend("path", "Parent's trail");
    t.legend("frontier", "Circle of radius sigma");
    t.legend("rejected", "Worse child");
    t.legend("done", "Final parent");
    t.note("The colours show log(1 + f), lower is better");
    let chart = t.plot("progress", &["value", "step size"], "generation", "log₁₀");
    let mut prng = Prng::new(input["seed"].as_u64());
    let strategy = Strategy {
        start_x: input["start"][0].as_f64(),
        start_y: input["start"][1].as_f64(),
        sigma: input["sigma"].as_f64(),
        grow: input["grow"].as_f64(),
        generations: input["generations"].as_i64(),
    };
    evolve(&mut plane, &chart, t, &s, &strategy, &mut prng);
}
