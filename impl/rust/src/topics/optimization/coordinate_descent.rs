//! Coordinate descent: minimise along one axis at a time, raced against gradient descent from the same start.

use algoviz::prelude::*;

/// f = a·dx² + b·dy² + c·dx·dy with dx and dy measured from the bowl's lowest point (cx, cy).
/// The cross term c tilts the bowl away from the axes; 4ab > c² keeps it a bowl.
struct Bowl {
    cx: f64,
    cy: f64,
    a: f64,
    b: f64,
    c: f64,
}

/// The function to minimise. Lower is better.
fn value(bowl: &Bowl, x: f64, y: f64) -> f64 {
    let dx = x - bowl.cx;
    let dy = y - bowl.cy;
    bowl.a * dx * dx + bowl.b * dy * dy + bowl.c * dx * dy
}

/// The slope along x and along y.
fn gradient(bowl: &Bowl, x: f64, y: f64) -> (f64, f64) {
    let dx = x - bowl.cx;
    let dy = y - bowl.cy;
    (2.0 * bowl.a * dx + bowl.c * dy, 2.0 * bowl.b * dy + bowl.c * dx)
}

/// The lowest point of the bowl along the horizontal line through y: where the slope along x is zero.
fn best_x(bowl: &Bowl, y: f64) -> f64 {
    bowl.cx - bowl.c * (y - bowl.cy) / (2.0 * bowl.a)
}

/// The lowest point along the vertical line through x.
fn best_y(bowl: &Bowl, x: f64) -> f64 {
    bowl.cy - bowl.c * (x - bowl.cx) / (2.0 * bowl.b)
}

/// How the race is run.
struct Settings {
    rate: f64,
    tolerance: f64,
    max_steps: i64,
}

/// One step of each method in turn until both have settled or the steps run out.
fn race(plane: &mut TracedPlane, chart: &TracedPlot, t: &Tracer, bowl: &Bowl, start: (f64, f64), settings: &Settings) {
    let (mut cd_x, mut cd_y) = start;
    let (mut gd_x, mut gd_y) = start;
    let coordinate = plane.add_with(cd_x, cd_y, "coordinate", "dot");
    plane.path("coordinate trail", &[(cd_x, cd_y)], false, "tree");
    let gradient_walker = plane.add_with(gd_x, gd_y, "gradient", "dot");
    plane.path("gradient trail", &[(gd_x, gd_y)], false, "active");
    chart.add("coordinate", 0, value(bowl, cd_x, cd_y));
    chart.add("gradient", 0, value(bowl, gd_x, gd_y));
    let mut cd_running = true;
    let mut gd_running = true;
    let limit = settings.tolerance * settings.tolerance; // compare squared slopes, so no square root is needed

    for step in 1..=settings.max_steps {
        if !cd_running && !gd_running {
            break;
        }
        t.set("step", step);
        if cd_running {
            let (gx, gy) = gradient(bowl, cd_x, cd_y);
            if gx * gx + gy * gy < limit {
                cd_running = false;
                plane.mark(coordinate, "done");
                plane.path("line", &[], false, None);
                t.set("coordinate settled after", step - 1);
            } else {
                // Odd steps search along x, even steps along y; each jumps straight to the lowest point of its line.
                if step % 2 == 1 {
                    plane.path("line", &[(plane.x_min(), cd_y), (plane.x_max(), cd_y)], false, "frontier");
                    cd_x = best_x(bowl, cd_y);
                } else {
                    plane.path("line", &[(cd_x, plane.y_min()), (cd_x, plane.y_max())], false, "frontier");
                    cd_y = best_y(bowl, cd_x);
                }
                plane.move_to(coordinate, cd_x, cd_y);
                plane.extend("coordinate trail", cd_x, cd_y);
                chart.add("coordinate", step, value(bowl, cd_x, cd_y));
            }
        }
        if gd_running {
            let (gx, gy) = gradient(bowl, gd_x, gd_y);
            if gx * gx + gy * gy < limit {
                gd_running = false;
                plane.mark(gradient_walker, "done");
                t.set("gradient settled after", step - 1);
            } else {
                // Both coordinates at once, a fixed share of the slope; the edge of the map stops a step.
                gd_x = (gd_x - settings.rate * gx).max(plane.x_min()).min(plane.x_max());
                gd_y = (gd_y - settings.rate * gy).max(plane.y_min()).min(plane.y_max());
                plane.move_to(gradient_walker, gd_x, gd_y);
                plane.extend("gradient trail", gd_x, gd_y);
                chart.add("gradient", step, value(bowl, gd_x, gd_y));
            }
        }
    }

    if cd_running || gd_running {
        t.note(format!("Reached the steps limit, {}", settings.max_steps));
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let shape = &input["bowl"];
    let bowl = Bowl {
        cx: shape[0].as_f64(),
        cy: shape[1].as_f64(),
        a: shape[2].as_f64(),
        b: shape[3].as_f64(),
        c: shape[4].as_f64(),
    };
    let mut plane = t.plane("landscape", &input["plane"]);
    plane.set_field(41, 41, |x, y| value(&bowl, x, y), false);
    t.legend("frontier", "Line being searched");
    t.legend("tree", "Coordinate descent");
    t.legend("active", "Gradient descent");
    t.note("Lower is better. Coordinate descent changes one coordinate per step; gradient descent changes both");
    let chart = t.plot("value", &["coordinate", "gradient"], "step", "value");
    let settings = Settings {
        rate: input["rate"].as_f64(),
        tolerance: input["tolerance"].as_f64(),
        max_steps: input["max_steps"].as_i64(),
    };
    race(&mut plane, &chart, t, &bowl, (input["start"][0].as_f64(), input["start"][1].as_f64()), &settings);
}
