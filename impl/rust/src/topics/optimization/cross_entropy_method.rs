//! Cross-entropy method: sample from a Gaussian, keep the best samples, refit the Gaussian to them, repeat.

use algoviz::prelude::*;

const OUTLINE: i64 = 24; // corners of the polygon drawn for the Gaussian's outline

struct Hill {
    cx: f64,
    cy: f64,
    tall: f64,
    wide: f64,
}

/// The landscape: a sum of smooth hills. Higher is better.
fn height(hills: &[Hill], x: f64, y: f64) -> f64 {
    let mut total = 0.0;
    for hill in hills {
        let dx = x - hill.cx;
        let dy = y - hill.cy;
        total += hill.tall * fmath::exp(-(dx * dx + dy * dy) / (2.0 * hill.wide * hill.wide));
    }
    total
}

/// The square root by Newton's iteration, written out so that all four languages get the same digits.
/// Starting above the root, each step at least halves the distance to it, and 60 steps are plenty for the
/// spreads and radii met here. In your own code, call f64::sqrt.
fn square_root(value: f64) -> f64 {
    if value <= 0.0 {
        return 0.0;
    }
    let mut root = (value + 1.0) / 2.0; // never below the true root
    for _ in 0..60 {
        root = (root + value / root) / 2.0;
    }
    root
}

/// Two independent standard normal numbers from two uniform ones (the Box-Muller transform).
fn gaussian_pair(prng: &mut Prng) -> (f64, f64) {
    let u = 1.0 - prng.next_double(); // in (0, 1], so its logarithm is finite
    let v = prng.next_double();
    let radius = square_root(-2.0 * fmath::log(u));
    let angle = 2.0 * fmath::PI * v;
    (radius * fmath::cos(angle), radius * fmath::sin(angle))
}

/// The ellipse two spreads out from the mean along each axis: most samples land inside it.
fn outline(mx: f64, my: f64, sx: f64, sy: f64) -> Vec<(f64, f64)> {
    let mut points = Vec::new();
    for k in 0..OUTLINE {
        let angle = 2.0 * fmath::PI * k as f64 / OUTLINE as f64;
        points.push((mx + 2.0 * sx * fmath::cos(angle), my + 2.0 * sy * fmath::sin(angle)));
    }
    points
}

/// Sample numbers from the highest value to the lowest. Of equal values the earlier sample comes first.
fn best_first(values: &[f64]) -> Vec<usize> {
    let mut order: Vec<usize> = (0..values.len()).collect();
    for i in 1..order.len() {
        let mut k = i;
        while k > 0 && values[order[k]] > values[order[k - 1]] {
            order.swap(k, k - 1);
            k -= 1;
        }
    }
    order
}

/// Where the search starts and how it is run.
struct Search {
    mean: (f64, f64),
    spread: (f64, f64),
    samples: usize,
    elite: usize,
    smoothing: f64,
    generations: i64,
}

/// Run the given number of generations. Return the final mean.
fn cross_entropy(
    plane: &mut TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
    hills: &[Hill],
    search: &Search,
    prng: &mut Prng,
) -> (f64, f64) {
    let Search { mean, spread, samples, elite, smoothing, generations } = *search;
    let (mut mx, mut my) = mean;
    let (mut sx, mut sy) = spread;
    let centre = plane.add_with(mx, my, "mean", "diamond");
    plane.path("two spreads", &outline(mx, my, sx, sy), true, "frontier");
    let mut population: Vec<usize> = Vec::new();

    for generation in 1..=generations {
        t.set("generation", generation);
        plane.remove_all(&population);
        // Sample a generation from the current Gaussian, kept on the map.
        population.clear();
        let mut values = Vec::new();
        for _ in 0..samples {
            let (zx, zy) = gaussian_pair(prng);
            let x = (mx + sx * zx).max(plane.x_min()).min(plane.x_max());
            let y = (my + sy * zy).max(plane.y_min()).min(plane.y_max());
            population.push(plane.add(x, y));
            values.push(height(hills, x, y));
        }

        // Keep the elite: the best `elite` samples.
        let order = best_first(&values);
        let mut chosen_points = Vec::new();
        let mut other_points = Vec::new();
        for (k, &i) in order.iter().enumerate() {
            if k < elite {
                chosen_points.push(population[i]);
            } else {
                other_points.push(population[i]);
            }
        }
        plane.mark_all(&chosen_points, "done");
        plane.mark_all(&other_points, "rejected");
        chart.add("best sample", generation, values[order[0]]);

        // Refit: the mean and spread of the elite, blended with the old ones by the smoothing weight.
        let mut sum_x = 0.0;
        let mut sum_y = 0.0;
        for &i in &order[..elite] {
            sum_x += plane.x(population[i]);
            sum_y += plane.y(population[i]);
        }
        let fit_x = sum_x / elite as f64;
        let fit_y = sum_y / elite as f64;
        let mut square_x = 0.0;
        let mut square_y = 0.0;
        for &i in &order[..elite] {
            let dx = plane.x(population[i]) - fit_x;
            let dy = plane.y(population[i]) - fit_y;
            square_x += dx * dx;
            square_y += dy * dy;
        }
        mx = smoothing * fit_x + (1.0 - smoothing) * mx;
        my = smoothing * fit_y + (1.0 - smoothing) * my;
        sx = smoothing * square_root(square_x / elite as f64) + (1.0 - smoothing) * sx;
        sy = smoothing * square_root(square_y / elite as f64) + (1.0 - smoothing) * sy;
        plane.move_to(centre, mx, my);
        plane.path("two spreads", &outline(mx, my, sx, sy), true, "frontier");
        t.set("spread x", sx);
        t.set("spread y", sy);
        chart.add("height at the mean", generation, height(hills, mx, my));
    }

    plane.mark(centre, "path");
    (mx, my)
}

pub fn run(input: &Json, t: &Tracer) {
    let hills: Vec<Hill> = input["hills"]
        .as_array()
        .iter()
        .map(|hill| Hill { cx: hill[0].as_f64(), cy: hill[1].as_f64(), tall: hill[2].as_f64(), wide: hill[3].as_f64() })
        .collect();
    let mut plane = t.plane("landscape", &input["plane"]);
    plane.set_field(33, 33, |x, y| height(&hills, x, y), true);
    t.legend("done", "Elite");
    t.legend("rejected", "Not elite");
    t.legend("frontier", "Two spreads from the mean");
    let chart = t.plot("progress", &["best sample", "height at the mean"], "generation", "height");
    let mut prng = Prng::new(input["seed"].as_u64());
    let search = Search {
        mean: (input["mean"][0].as_f64(), input["mean"][1].as_f64()),
        spread: (input["spread"][0].as_f64(), input["spread"][1].as_f64()),
        samples: input["samples"].as_usize(),
        elite: input["elite"].as_usize(),
        smoothing: input["smoothing"].as_f64(),
        generations: input["generations"].as_i64(),
    };
    cross_entropy(&mut plane, &chart, t, &hills, &search, &mut prng);
}
