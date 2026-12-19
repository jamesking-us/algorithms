//! Ant colony optimisation: ants build tours by chance, favouring short roads and roads on good tours.

use algoviz::prelude::*;

type Matrix = Vec<Vec<f64>>;

/// The straight-line distance between every pair of cities.
fn road_lengths(xs: &[f64], ys: &[f64]) -> Matrix {
    let n = xs.len();
    let mut length = vec![vec![0.0; n]; n];
    for i in 0..n {
        for j in 0..n {
            let dx = xs[i] - xs[j];
            let dy = ys[i] - ys[j];
            length[i][j] = (dx * dx + dy * dy).sqrt();
        }
    }
    length
}

/// The base multiplied by itself `exponent` times. The exponents here are small whole numbers.
fn power(base: f64, exponent: i64) -> f64 {
    let mut result = 1.0;
    for _ in 0..exponent {
        result *= base;
    }
    result
}

/// The length of a round trip through the cities in the order given.
fn tour_length(length: &Matrix, tour: &[usize]) -> f64 {
    let n = tour.len();
    let mut total = 0.0;
    for k in 0..n {
        total += length[tour[k]][tour[(k + 1) % n]];
    }
    total
}

/// The positions of a tour's cities, in the order it visits them.
fn route(xs: &[f64], ys: &[f64], tour: &[usize]) -> Vec<(f64, f64)> {
    tour.iter().map(|&city| (xs[city], ys[city])).collect()
}

/// How the colony searches.
struct Colony {
    ants: usize,
    iterations: i64,
    alpha: i64,
    beta: i64,
    evaporation: f64,
    deposit: f64,
}

/// One ant's tour: from a random city, keep choosing the next city by chance, weighted by appeal.
fn build_tour(
    plane: &TracedPlane,
    cities: &[usize],
    length: &Matrix,
    pheromone: &Matrix,
    colony: &Colony,
    prng: &mut Prng,
) -> Vec<usize> {
    let n = cities.len();
    let mut current = prng.next_int(n);
    let mut visited = vec![false; n];
    visited[current] = true;
    let mut tour = vec![current];
    plane.mark(cities[current], "active");
    plane.path("ant tour", &[(plane.x(cities[current]), plane.y(cities[current]))], false, "frontier");

    while tour.len() < n {
        // The appeal of a road is the strength of its trail to the power alpha
        // times its nearness (one over its length) to the power beta.
        let mut appeal = vec![0.0; n];
        let mut total = 0.0;
        for city in 0..n {
            if !visited[city] {
                let trail = power(pheromone[current][city], colony.alpha);
                let nearness = power(1.0 / length[current][city], colony.beta);
                appeal[city] = trail * nearness;
                total += appeal[city];
            }
        }

        // Spin a wheel on which every city still to visit has a slice as wide as its appeal.
        let mut spin = prng.next_double() * total;
        let mut chosen = None;
        for city in 0..n {
            if !visited[city] {
                chosen = Some(city);
                spin -= appeal[city];
                if spin < 0.0 {
                    break;
                }
            }
        }

        let chosen = chosen.unwrap();
        visited[chosen] = true;
        tour.push(chosen);
        current = chosen;
        plane.mark(cities[current], "active");
        plane.extend("ant tour", plane.x(cities[current]), plane.y(cities[current]));
    }

    plane.mark_all(cities, "idle");
    tour
}

/// For the picture only: the strongest trail that passes near a position, fading away from its road.
fn trail_near(xs: &[f64], ys: &[f64], pheromone: &Matrix, x: f64, y: f64) -> f64 {
    let reach = 0.045; // how far from a road its trail is still drawn
    let mut strongest = 0.0;
    let n = xs.len();
    for i in 0..n {
        for j in i + 1..n {
            // How far along the road from i to j is the place on it nearest to (x, y)?
            let road_x = xs[j] - xs[i];
            let road_y = ys[j] - ys[i];
            let along =
                (((x - xs[i]) * road_x + (y - ys[i]) * road_y) / (road_x * road_x + road_y * road_y)).clamp(0.0, 1.0);
            let dx = x - (xs[i] + along * road_x);
            let dy = y - (ys[i] + along * road_y);
            let shown = pheromone[i][j] * (1.0 - (dx * dx + dy * dy) / (reach * reach));
            if shown > strongest {
                strongest = shown;
            }
        }
    }
    (strongest * 100.0).floor() / 100.0 // hundredths are plenty for a picture
}

/// Return the shortest tour any ant found, and its length. The cities must all be in different places.
fn ant_colony(
    plane: &TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
    cities: &[usize],
    colony: &Colony,
    prng: &mut Prng,
) -> (Vec<usize>, f64) {
    let n = cities.len();
    let mut xs = Vec::new();
    let mut ys = Vec::new();
    for &city in cities {
        xs.push(plane.x(city));
        ys.push(plane.y(city));
    }
    let length = road_lengths(&xs, &ys);
    let mut pheromone: Matrix = vec![vec![1.0; n]; n]; // every road starts with the same trail
    plane.set_field(49, 49, |x, y| trail_near(&xs, &ys, &pheromone, x, y), false);
    let mut best_tour: Vec<usize> = Vec::new();
    let mut best_length = 0.0;

    for iteration in 1..=colony.iterations {
        t.set("iteration", iteration);
        let mut tours: Vec<Vec<usize>> = Vec::new();
        let mut lengths: Vec<f64> = Vec::new();
        let mut total = 0.0;
        for _ in 0..colony.ants {
            if iteration > 1 {
                t.pause(); // after the first iteration only the finished tour is shown
            }
            let tour = build_tour(plane, cities, &length, &pheromone, colony, prng);
            t.resume();
            let travelled = tour_length(&length, &tour);
            plane.path("ant tour", &route(&xs, &ys, &tour), true, "frontier");
            t.set("tour length", travelled);
            if best_tour.is_empty() || travelled < best_length {
                best_tour = tour.clone();
                best_length = travelled;
                plane.path("best tour", &route(&xs, &ys, &tour), true, "path");
                t.set("best length", best_length);
            }
            tours.push(tour);
            lengths.push(travelled);
            total += travelled;
        }

        // Every trail fades a little, then each ant strengthens the roads of its own tour:
        // the shorter the tour, the more it lays down.
        let kept = 1.0 - colony.evaporation;
        for row in pheromone.iter_mut() {
            for value in row.iter_mut() {
                *value *= kept;
            }
        }
        for ant in 0..colony.ants {
            for k in 0..n {
                let a = tours[ant][k];
                let b = tours[ant][(k + 1) % n];
                pheromone[a][b] += colony.deposit / lengths[ant];
                pheromone[b][a] = pheromone[a][b];
            }
        }
        plane.set_field(49, 49, |x, y| trail_near(&xs, &ys, &pheromone, x, y), false);
        chart.add("best", iteration, best_length);
        chart.add("mean", iteration, total / colony.ants as f64);
        if iteration == 1 && colony.iterations > 1 {
            t.note("That iteration showed every choice. From here on each ant's finished tour is drawn in one step");
        }
    }

    plane.path("ant tour", &[], false, None);
    (best_tour, best_length)
}

pub fn run(input: &Json, t: &Tracer) {
    let mut plane = t.plane("map", &input["plane"]);
    let mut cities = Vec::new();
    for city in input["cities"].as_array() {
        cities.push(plane.add_with(city["x"].as_f64(), city["y"].as_f64(), city["label"].as_str(), "dot"));
    }
    let chart = t.plot("length", &["best", "mean"], "iteration", "tour length");
    let mut prng = Prng::new(input["seed"].as_u64());
    let colony = Colony {
        ants: input["ants"].as_usize(),
        iterations: input["iterations"].as_i64(),
        alpha: input["alpha"].as_i64(),
        beta: input["beta"].as_i64(),
        evaporation: input["evaporation"].as_f64(),
        deposit: input["deposit"].as_f64(),
    };
    ant_colony(&plane, &chart, t, &cities, &colony, &mut prng);
}
