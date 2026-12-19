//! Hill climbing: keep stepping to the highest neighbouring position until no neighbour is higher.

use algoviz::prelude::*;

struct Hill {
    cx: f64,
    cy: f64,
    tall: f64,
    wide: f64,
}

/// Where the neighbours of a position lie, in steps: north, east, south and west, then the four diagonals.
const DIRECTIONS: [(i64, i64); 8] = [(0, 1), (1, 0), (0, -1), (-1, 0), (1, 1), (1, -1), (-1, -1), (-1, 1)];

/// The landscape: a sum of smooth hills. This is what the climber tries to raise.
fn height(hills: &[Hill], x: f64, y: f64) -> f64 {
    let mut total = 0.0;
    for hill in hills {
        let dx = x - hill.cx;
        let dy = y - hill.cy;
        total += hill.tall * fmath::exp(-(dx * dx + dy * dy) / (2.0 * hill.wide * hill.wide));
    }
    total
}

/// Move the climber uphill until it stands on a local maximum. Return the height it reaches.
fn climb(
    plane: &mut TracedPlane,
    t: &Tracer,
    hills: &[Hill],
    climber: usize,
    trail: &str,
    step: f64,
    directions: usize,
) -> f64 {
    let mut here = height(hills, plane.x(climber), plane.y(climber));
    loop {
        t.set("height", here);
        // Look one step away in each direction and remember the highest neighbour that beats this position.
        let mut best: Option<usize> = None;
        let mut best_height = here;
        let mut neighbours = Vec::new();
        for &(dx, dy) in &DIRECTIONS[..directions] {
            let x = plane.x(climber) + dx as f64 * step;
            let y = plane.y(climber) + dy as f64 * step;
            if x < plane.x_min() || x > plane.x_max() || y < plane.y_min() || y > plane.y_max() {
                continue; // there is no ground beyond the edge
            }
            let neighbour = plane.add(x, y);
            plane.probe(neighbour);
            neighbours.push(neighbour);
            let there = height(hills, x, y);
            if there > best_height {
                best = Some(neighbour);
                best_height = there;
            }
        }

        let Some(best) = best else {
            t.note("No neighbour is higher: this is a local maximum");
            plane.remove_all(&neighbours);
            return here;
        };
        plane.mark(best, "active");
        plane.move_to(climber, plane.x(best), plane.y(best));
        plane.extend(trail, plane.x(best), plane.y(best));
        plane.remove_all(&neighbours);
        here = best_height;
    }
}

/// How the climbs are made.
struct Search {
    step: f64,
    directions: usize,
    restarts: i64,
}

/// Climb from the start, then from `restarts` random places. Return the highest position reached.
fn hill_climbing(
    plane: &mut TracedPlane,
    t: &Tracer,
    hills: &[Hill],
    start: (f64, f64),
    search: &Search,
    prng: &mut Prng,
) -> (f64, f64) {
    let (mut x, mut y) = start;
    let mut best: Option<usize> = None;
    let mut best_height = 0.0;
    for attempt in 0..=search.restarts {
        if attempt > 0 {
            // A restart: begin again somewhere chosen at random.
            t.set("climb", attempt + 1);
            x = plane.x_min() + prng.next_double() * (plane.x_max() - plane.x_min());
            y = plane.y_min() + prng.next_double() * (plane.y_max() - plane.y_min());
        }
        let climber = plane.add_with(x, y, "climber", "dot");
        plane.probe(climber);
        let trail = if attempt == 0 { "trail".to_string() } else { format!("trail {}", attempt + 1) };
        plane.path(&trail, &[(x, y)], false, None);
        let reached = climb(plane, t, hills, climber, &trail, search.step, search.directions);

        // Keep whichever climber stands higher: the best so far, or this one.
        if best.is_none() || reached > best_height {
            if let Some(old) = best {
                plane.remove(old);
            }
            best = Some(climber);
            best_height = reached;
            plane.mark(climber, "done");
        } else {
            plane.remove(climber);
        }
        t.set("best height", best_height);
    }

    let best = best.unwrap();
    plane.mark(best, "path");
    (plane.x(best), plane.y(best))
}

pub fn run(input: &Json, t: &Tracer) {
    let hills: Vec<Hill> = input["hills"]
        .as_array()
        .iter()
        .map(|hill| Hill { cx: hill[0].as_f64(), cy: hill[1].as_f64(), tall: hill[2].as_f64(), wide: hill[3].as_f64() })
        .collect();
    let mut plane = t.plane("landscape", &input["plane"]);
    plane.set_field(33, 33, |x, y| height(&hills, x, y), true);
    let mut prng = Prng::new(input["seed"].as_u64());
    let search = Search {
        step: input["step"].as_f64(),
        directions: input["directions"].as_usize(),
        restarts: input["restarts"].as_i64(),
    };
    hill_climbing(&mut plane, t, &hills, (input["start"][0].as_f64(), input["start"][1].as_f64()), &search, &mut prng);
}
