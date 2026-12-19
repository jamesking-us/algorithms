//! Held-Karp: the shortest round trip through every city, by dynamic programming over sets of cities.

use algoviz::prelude::*;

/// How many cities are in a subset. Bit k of a subset is set when city k is in it.
fn count_cities(mut subset: usize) -> usize {
    let mut count = 0;
    while subset > 0 {
        count += subset & 1;
        subset >>= 1;
    }
    count
}

/// The length of the road from city u to city v.
fn road(g: &TracedGraph, u: usize, v: usize) -> i64 {
    g.weight(u, v) as i64
}

/// A short name for a set of cities: their labels run together.
///
/// A set of more than three cities is named by the cities it leaves out, after a minus
/// sign, or is called "all" if it leaves out none: longer names would not fit over a column.
fn set_label(g: &TracedGraph, subset: usize) -> String {
    let mut inside = String::new();
    let mut outside = String::new();
    for city in 1..g.size() {
        if subset & (1 << city) != 0 {
            inside += g.label(city);
        } else {
            outside += g.label(city);
        }
    }
    if count_cities(subset) <= 3 {
        return inside;
    }
    if outside.is_empty() {
        "all".to_string()
    } else {
        format!("-{outside}")
    }
}

/// Return the length of a shortest tour that starts and ends at city 0, and the tour itself.
///
/// Every pair of cities must be joined by a road, and there must be at least two cities.
fn held_karp(g: &TracedGraph, t: &Tracer) -> (i64, Vec<usize>) {
    let n = g.size();
    // Every non-empty set of cities that leaves out the start, smallest sets first.
    let mut subsets = Vec::new();
    let mut column_of = vec![0usize; 1 << n];
    for size in 1..n {
        for subset in (2..(1usize << n)).step_by(2) {
            if count_cities(subset) == size {
                column_of[subset] = subsets.len();
                subsets.push(subset);
            }
        }
    }

    // The cell for city j and set S holds the length of the shortest path that starts at
    // city 0, visits every city of S and no other, and ends at j, which is in S.
    // City j has row j - 1; the sets are the columns.
    let mut row_labels = Vec::new();
    for city in 1..n {
        row_labels.push(g.label(city).to_string());
    }
    let mut col_labels = Vec::new();
    for &subset in &subsets {
        col_labels.push(set_label(g, subset));
    }
    let mut cost = t.table("cost", &row_labels, &col_labels);

    let mut quiet = false; // with six cities or more, the candidates for the larger sets are not shown
    for &subset in &subsets {
        if n > 5 && count_cities(subset) == 3 && !quiet {
            quiet = true;
            t.note("Larger sets are filled in the same way. From here on only the result in each cell is shown");
        }
        for last in 1..n {
            if subset & (1 << last) == 0 {
                continue;
            }
            let rest = subset ^ (1 << last); // the cities visited before the last one
            if rest == 0 {
                g.inspect(0, last);
                cost.set(last - 1, column_of[subset], road(g, 0, last)); // straight from the start
                continue;
            }
            if quiet {
                t.pause();
            }
            let mut shortest = -1;
            for before in 1..n {
                if rest & (1 << before) != 0 {
                    let so_far = cost.get(before - 1, column_of[rest]);
                    g.inspect(before, last);
                    let candidate = so_far + road(g, before, last);
                    if shortest < 0 || candidate < shortest {
                        shortest = candidate;
                    }
                }
            }
            t.resume();
            cost.set(last - 1, column_of[subset], shortest);
        }
    }

    // Close the tour: from the last city of a path through all of them, go back to the start.
    let everything = *subsets.last().unwrap();
    let mut best_length = -1;
    let mut best_last = 0;
    for last in 1..n {
        let so_far = cost.get(last - 1, column_of[everything]);
        g.inspect(last, 0);
        let candidate = so_far + road(g, last, 0);
        if best_length < 0 || candidate < best_length {
            best_length = candidate;
            best_last = last;
        }
    }
    t.set("tour length", best_length);

    // Walk back through the table. Each cell on the way was built from one cell of the set
    // without its last city: the first one that gives exactly the cell's value.
    let mut tour = vec![0usize; n + 1];
    g.mark_edge(best_last, 0, "path");
    let mut subset = everything;
    let mut last = best_last;
    for position in (1..n).rev() {
        tour[position] = last;
        cost.mark(last - 1, column_of[subset], "path");
        let rest = subset ^ (1 << last);
        let mut previous = 0; // the start, unless a city of the rest leads here
        for before in 1..n {
            if rest & (1 << before) != 0 {
                let through = cost.value(before - 1, column_of[rest]) + road(g, before, last);
                if through == cost.value(last - 1, column_of[subset]) {
                    previous = before;
                    break;
                }
            }
        }
        g.mark_edge(previous, last, "path");
        subset = rest;
        last = previous;
    }

    let mut order = t.list_of("tour", "cities");
    for &city in &tour {
        order.append(city);
    }
    (best_length, tour)
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("cities", &input["graph"]);
    held_karp(&g, t);
}
