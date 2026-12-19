//! The power of two choices: balls (requests) are placed in bins (servers) one at a time. Placing each
//! ball in a random bin leaves some bins far fuller than average. Looking at two random bins and taking
//! the less loaded one brings the fullest bin down to near the average, almost as well as always taking
//! the least loaded bin of all, which needs to know every load. When the loads a dispatcher sees are
//! stale, refreshed only every few balls, "least loaded" sends a whole batch to the same bin, while two
//! random choices spread it.

use algoviz::prelude::*;

const STRATEGIES: [&str; 3] = ["random", "two choices", "least loaded"];

/// The bin with the smallest load; the first such bin on a tie.
fn least(loads: &[i64]) -> usize {
    let mut best = 0;
    for b in 1..loads.len() {
        if loads[b] < loads[best] {
            best = b;
        }
    }
    best
}

pub fn run(input: &Json, t: &Tracer) {
    let bins = input["bins"].as_usize();
    let balls = input["balls"].as_i64();
    let stale = input["stale"].as_i64(); // loads are refreshed every `stale` balls; 1 is fresh
    let mut prng = Prng::new(input["seed"].as_u64());
    t.legend("target", "Fullest bin");
    let labels: Vec<String> = (0..bins).map(|b| b.to_string()).collect();
    let mut arrays: Vec<TracedArray> =
        STRATEGIES.iter().map(|name| t.labelled_array(name, vec![0; bins], &labels)).collect();
    let chart = t.plot_with(
        "fullest bin",
        &STRATEGIES,
        "balls placed",
        "balls in the fullest bin",
        &PlotOptions { steps: &STRATEGIES, ..Default::default() },
    );
    chart.reference("average at the end", balls as f64 / bins as f64);
    let mut loads = vec![vec![0i64; bins]; STRATEGIES.len()];
    let mut seen = loads.clone(); // the loads as the dispatcher last saw them
    let mut fullest = [0i64; 3];
    let mut top: [Option<usize>; 3] = [None; 3]; // a bin holding that many, marked
    for name in STRATEGIES {
        chart.add(name, 0, 0);
    }
    for ball in 0..balls {
        if ball % stale == 0 {
            if ball == stale && stale > 1 {
                t.note(format!(
                    "The loads are refreshed. Until now least loaded sent every ball to bin {}: on loads up to {stale} \
                     balls old it looked the emptiest every time",
                    least(&seen[2])
                ));
            }
            seen = loads.clone();
        }
        let first = prng.next_int(bins);
        let mut second = prng.next_int(bins - 1);
        if second >= first {
            second += 1; // two different bins
        }
        arrays[1].pointer("first", first);
        arrays[1].pointer("second", second);
        let other = prng.next_int(bins);
        let chosen = [other, if seen[1][first] <= seen[1][second] { first } else { second }, least(&seen[2])];
        for s in 0..STRATEGIES.len() {
            let b = chosen[s];
            loads[s][b] += 1;
            let load = loads[s][b];
            arrays[s].set(b, load);
            if load > fullest[s] {
                fullest[s] = load;
                chart.add(STRATEGIES[s], ball + 1, fullest[s]);
                if top[s] != Some(b) {
                    if let Some(previous) = top[s] {
                        arrays[s].mark(previous, "idle");
                    }
                    arrays[s].mark(b, "target");
                    top[s] = Some(b);
                }
            }
        }
    }
    arrays[1].pointer("first", -1);
    arrays[1].pointer("second", -1);
    for s in 0..STRATEGIES.len() {
        chart.add(STRATEGIES[s], balls, fullest[s]);
    }
    t.note(format!(
        "{balls} balls in {bins} bins. Fullest bin: random {}, two choices {}, least loaded {}",
        fullest[0], fullest[1], fullest[2]
    ));
}
