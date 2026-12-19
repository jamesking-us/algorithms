//! Retry with exponential backoff and jitter: clients call a service that accepts only `capacity` calls
//! per time step and rejects the rest. A rejected client tries again later, and how much later is the whole
//! question: at once, after a fixed delay, after a delay that doubles with every rejection, or after a random
//! part of that doubling delay (jitter), which is what stops clients that failed together from returning
//! together.

use algoviz::prelude::*;

/// How a client waits: the strategy, its base delay and the most it ever waits.
struct Backoff<'a> {
    strategy: &'a str,
    base: i64,
    limit: i64,
}

/// How many steps a client waits after its `rejections`-th rejection in a row.
fn wait_steps(backoff: &Backoff, rejections: i64, prng: &mut Prng) -> i64 {
    let (base, limit) = (backoff.base, backoff.limit);
    if backoff.strategy == "immediate" {
        return 1;
    }
    if backoff.strategy == "fixed" {
        return base;
    }
    let mut window = base; // base, 2 * base, 4 * base, ... but never more than `limit`
    for _ in 0..rejections - 1 {
        if window >= limit {
            break;
        }
        window *= 2;
    }
    if window > limit {
        window = limit;
    }
    if backoff.strategy == "exponential" {
        return window;
    }
    1 + prng.next_int(window) // full jitter: anywhere in the window, chosen at random
}

/// What the simulation draws on.
struct Views<'a> {
    timeline: &'a mut TracedGrid,
    chart: &'a TracedPlot,
    t: &'a Tracer,
}

/// Run `steps` time steps. Client c makes its first call at step arrivals[c]; in each step the service
/// serves the first `capacity` callers, lowest client number first. Return the step at which each client
/// was served (none if it never was) and the number of rejected calls.
fn simulate(
    arrivals: &[i64],
    capacity: i64,
    steps: i64,
    backoff: &Backoff,
    prng: &mut Prng,
    views: Views,
) -> (Vec<Option<i64>>, i64) {
    let Views { timeline, chart, t } = views;
    let clients = arrivals.len();
    let mut next_call = arrivals.to_vec();
    let mut rejections = vec![0; clients];
    let mut served_at: Vec<Option<i64>> = vec![None; clients];
    let mut wasted = 0;
    for step in 0..steps {
        let mut calls = 0;
        for c in 0..clients {
            if served_at[c].is_some() || next_call[c] != step {
                continue;
            }
            calls += 1;
            timeline.set(c, step, rejections[c] + 1); // which attempt this is
            if calls <= capacity {
                served_at[c] = Some(step);
                timeline.mark(c, step, "done");
            } else {
                wasted += 1;
                rejections[c] += 1;
                next_call[c] = step + wait_steps(backoff, rejections[c], prng);
                timeline.mark(c, step, "rejected");
            }
        }
        chart.add("calls", step, calls);
        if calls > capacity {
            t.set("rejected calls", wasted);
        }
    }
    (served_at, wasted)
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Served");
    t.legend("rejected", "Rejected");
    let arrivals = input["arrivals"].as_i64_vec();
    let steps = input["steps"].as_i64();
    let capacity = input["capacity"].as_i64();
    let clients = arrivals.len();
    let rows: Vec<String> = (0..clients).map(|c| format!("client {}", c + 1)).collect();
    let columns: Vec<String> = (0..steps).map(|s| s.to_string()).collect();
    let mut timeline = t.table("calls", &rows, &columns);
    let chart = t.plot("load", &["calls", "capacity"], "step", "calls in the step");
    chart.add("capacity", 0, capacity); // a level line to compare the load against
    chart.add("capacity", steps - 1, capacity);
    t.set("rejected calls", 0);
    let mut prng = Prng::new(input["seed"].as_u64());
    let backoff =
        Backoff { strategy: input["strategy"].as_str(), base: input["base"].as_i64(), limit: input["limit"].as_i64() };
    let (served_at, wasted) =
        simulate(&arrivals, capacity, steps, &backoff, &mut prng, Views { timeline: &mut timeline, chart: &chart, t });
    let mut served = 0;
    let mut last = 0;
    for step in served_at.into_iter().flatten() {
        served += 1;
        if step > last {
            last = step;
        }
    }
    if served == clients {
        t.note(format!("All {served} clients were served by step {last}, at the price of {wasted} rejected calls"));
    } else {
        t.note(format!(
            "After {steps} steps {served} of {clients} clients have been served, at the price of {wasted} rejected calls"
        ));
    }
}
