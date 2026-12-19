//! A genetic algorithm: breed a population of candidate answers towards the top of a landscape.

use algoviz::prelude::*;

struct Hill {
    cx: f64,
    cy: f64,
    tall: f64,
    wide: f64,
}

/// The landscape: a sum of smooth hills. This is the fitness the algorithm tries to raise.
fn height(hills: &[Hill], x: f64, y: f64) -> f64 {
    let mut total = 0.0;
    for hill in hills {
        let dx = x - hill.cx;
        let dy = y - hill.cy;
        total += hill.tall * fmath::exp(-(dx * dx + dy * dy) / (2.0 * hill.wide * hill.wide));
    }
    total
}

/// The index of the largest fitness; the earliest one if several are equal.
fn fittest(fitness: &[f64]) -> usize {
    let mut best = 0;
    for i in 1..fitness.len() {
        if fitness[i] > fitness[best] {
            best = i;
        }
    }
    best
}

/// Selection: pick two individuals at random and return the fitter one.
fn tournament(plane: &TracedPlane, prng: &mut Prng, population: &[usize], fitness: &[f64]) -> usize {
    let a = prng.next_int(population.len());
    let b = prng.next_int(population.len());
    plane.pair(population[a], population[b]);
    let winner = if fitness[a] >= fitness[b] { a } else { b };
    plane.mark(population[winner], "active");
    winner
}

/// Mutation: now and then, nudge a gene by a random amount. The result stays within bounds.
fn mutate(prng: &mut Prng, mut gene: f64, rate: f64, spread: f64, low: f64, high: f64) -> f64 {
    if prng.next_double() < rate {
        gene += prng.next_gaussian() * spread;
    }
    gene.max(low).min(high)
}

/// Add this generation's best and mean fitness to the chart.
fn record(chart: &TracedPlot, t: &Tracer, generation: i64, fitness: &[f64]) {
    let mut total = 0.0;
    for &value in fitness {
        total += value;
    }
    let best = fitness[fittest(fitness)];
    chart.add("best", generation, best);
    chart.add("mean", generation, total / fitness.len() as f64);
    t.set("best fitness", best);
}

/// How the population is bred.
struct Breeding {
    size: usize,
    generations: i64,
    rate: f64,
    spread: f64,
}

/// Return the best position found. An individual's two genes are its x and y.
fn genetic_algorithm(
    plane: &mut TracedPlane,
    chart: &TracedPlot,
    t: &Tracer,
    hills: &[Hill],
    breeding: &Breeding,
    prng: &mut Prng,
) -> (f64, f64) {
    let size = breeding.size;
    let mut population: Vec<usize> = Vec::new();
    let mut fitness: Vec<f64> = Vec::new();
    for _ in 0..size {
        let x = plane.x_min() + prng.next_double() * (plane.x_max() - plane.x_min());
        let y = plane.y_min() + prng.next_double() * (plane.y_max() - plane.y_min());
        let individual = plane.add(x, y);
        plane.probe(individual);
        population.push(individual);
        fitness.push(height(hills, x, y));
    }
    record(chart, t, 0, &fitness);

    for generation in 1..=breeding.generations {
        t.set("generation", generation);
        // Elitism: the best individual passes to the next generation unchanged.
        let elite = fittest(&fitness);
        let mut child = plane.add(plane.x(population[elite]), plane.y(population[elite]));
        plane.mark(child, "frontier");
        let mut children = vec![child];
        let mut child_fitness = vec![fitness[elite]];

        while children.len() < size {
            let first = tournament(plane, prng, &population, &fitness);
            let second = tournament(plane, prng, &population, &fitness);
            // Crossover: each gene comes from one parent or the other.
            let x_parent = if prng.next_int(2) == 0 { first } else { second };
            let y_parent = if prng.next_int(2) == 0 { first } else { second };
            let x = plane.x(population[x_parent]);
            let y = plane.y(population[y_parent]);
            child = plane.add(x, y);
            plane.mark(child, "frontier");
            let mutated_x = mutate(prng, x, breeding.rate, breeding.spread, plane.x_min(), plane.x_max());
            let mutated_y = mutate(prng, y, breeding.rate, breeding.spread, plane.y_min(), plane.y_max());
            if mutated_x != x || mutated_y != y {
                plane.move_to(child, mutated_x, mutated_y);
            }
            plane.probe(child);
            children.push(child);
            child_fitness.push(height(hills, mutated_x, mutated_y));
            plane.mark(population[first], "idle");
            plane.mark(population[second], "idle");
        }

        // The children replace their parents.
        plane.remove_all(&population);
        plane.mark_all(&children, "idle");
        population = children;
        fitness = child_fitness;
        record(chart, t, generation, &fitness);
    }

    let best = fittest(&fitness);
    plane.mark(population[best], "path");
    (plane.x(population[best]), plane.y(population[best]))
}

pub fn run(input: &Json, t: &Tracer) {
    let hills: Vec<Hill> = input["hills"]
        .as_array()
        .iter()
        .map(|hill| Hill { cx: hill[0].as_f64(), cy: hill[1].as_f64(), tall: hill[2].as_f64(), wide: hill[3].as_f64() })
        .collect();
    let mut plane = t.plane("landscape", &input["plane"]);
    plane.set_field(33, 33, |x, y| height(&hills, x, y), true);
    let chart = t.plot("fitness", &["best", "mean"], "generation", "fitness");
    let mut prng = Prng::new(input["seed"].as_u64());
    let breeding = Breeding {
        size: input["population"].as_usize(),
        generations: input["generations"].as_i64(),
        rate: input["mutation_rate"].as_f64(),
        spread: input["mutation_spread"].as_f64(),
    };
    genetic_algorithm(&mut plane, &chart, t, &hills, &breeding, &mut prng);
}
