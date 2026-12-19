//! Hedged requests: a service usually answers quickly and now and then very slowly. Send a request, and
//! if no answer has come after a short delay send a second copy and take whichever answers first. The
//! slow tail of the latency distribution all but disappears, for a few percent more requests when the
//! delay is a high percentile of the usual latency. The service is a stand-in: every latency is drawn from
//! the shared Prng, and a slow period makes every copy slow.

use algoviz::prelude::*;

const DETAILED: i64 = 10; // requests drawn on the timeline
// The percentiles on the chart.
const CHARTED: [i64; 19] = [50, 55, 60, 65, 70, 75, 80, 85, 90, 91, 92, 93, 94, 95, 96, 97, 98, 99, 100];
const P50: usize = 0; // the columns of the summary table
const P95: usize = 1;
const P99: usize = 2;
const COPIES: usize = 3;
const NO_HEDGE: i64 = -1;

/// A stand-in for one call to the service: how long it takes to answer, in milliseconds. Most calls are
/// fast; `slow_percent` of them, and all of them during a slow period, are slow.
fn service_latency(spec: &Json, slow_period: bool, prng: &mut Prng) -> i64 {
    let slow = prng.next_int(100i64) < spec["slow_percent"].as_i64();
    if slow || slow_period {
        let from = spec["slow_from"].as_i64();
        return from + prng.next_int(spec["slow_to"].as_i64() - from + 1);
    }
    let from = spec["fast_from"].as_i64();
    from + prng.next_int(spec["fast_to"].as_i64() - from + 1)
}

/// The p-th percentile by nearest rank: the smallest value with at least p percent of the values at or
/// below it.
fn percentile(values: &[i64], p: i64) -> i64 {
    let mut ordered = values.to_vec();
    ordered.sort();
    let rank = (p * ordered.len() as i64 + 99) / 100;
    ordered[(rank.max(1) - 1) as usize]
}

/// When the answer arrives if a second copy goes out `delay` after the first, unless the first has
/// answered by then.
fn hedged(first: i64, second: i64, delay: i64) -> i64 {
    if delay == NO_HEDGE || first <= delay {
        return first;
    }
    first.min(delay + second)
}

/// Draw up to DETAILED requests from `start` on, one to a row: each copy as a line from when it is sent
/// to when it would answer, and a diamond where the answer that is used arrives.
fn draw_timeline(plane: &mut TracedPlane, first: &[i64], second: &[i64], delay: i64, start: i64, t: &Tracer) {
    let right = plane.x_max();
    let count = DETAILED.min(first.len() as i64 - start);
    if delay > 0 {
        plane.path("hedge delay", &[(delay as f64, 0.4), (delay as f64, DETAILED as f64 + 0.6)], false, "pivot");
    }
    let mut explained = false;
    for k in 0..count {
        let i = start + k;
        let one = first[i as usize];
        let two = second[i as usize];
        let y = (DETAILED - k) as f64;
        plane.path(&format!("request {}", i + 1), &[(0.0, y), ((one as f64).min(right), y)], false, "active");
        let answer = hedged(one, two, delay);
        if delay != NO_HEDGE && one > delay {
            plane.path(
                &format!("second copy of request {}", i + 1),
                &[(delay as f64, y - 0.35), (((delay + two) as f64).min(right), y - 0.35)],
                false,
                "frontier",
            );
        }
        let won_by_second = answer < one;
        let point = plane.add_with(
            (answer as f64).min(right),
            if won_by_second { y - 0.35 } else { y },
            format!("{answer} ms").as_str(),
            "diamond",
        );
        plane.mark(point, "done");
        if won_by_second && !explained && delay > 0 {
            explained = true;
            t.note(format!(
                "Request {}: no answer after {delay} ms, so a second copy goes out. It answers at {answer} ms; the \
                 first copy would have taken {one} ms",
                i + 1
            ));
        }
    }
}

/// Draw the latency at each charted percentile, without hedging and with it.
fn draw_percentiles(chart: &TracedPlot, plain: &[i64], raced: &[i64], hedging: bool) {
    for p in CHARTED {
        chart.add("without hedging", p, percentile(plain, p) as f64);
        if hedging {
            chart.add("with hedging", p, percentile(raced, p) as f64);
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "First copy");
    t.legend("frontier", "Second copy");
    t.legend("done", "The answer that is used");
    t.legend("pivot", "Hedge delay");
    let n = input["requests"].as_i64();
    let slow_from = input["slow_period_from"].as_i64();
    let slow_to = input["slow_period_to"].as_i64();
    let mut prng = Prng::new(input["seed"].as_u64());
    let mut first: Vec<i64> = Vec::new();
    let mut second: Vec<i64> = Vec::new();
    for i in 0..n {
        let slow_period = slow_from <= i && i < slow_to;
        first.push(service_latency(&input["service"], slow_period, &mut prng));
        second.push(service_latency(&input["service"], slow_period, &mut prng));
    }

    // When to send the second copy: a fixed delay, or a percentile of what one copy takes.
    let mut delay = input["hedge_delay"].as_i64();
    let hedge_percentile = input["hedge_percentile"].as_i64();
    if hedge_percentile > 0 {
        delay = percentile(&first, hedge_percentile);
        t.set("hedge delay (ms)", delay);
        t.note(format!(
            "{hedge_percentile}% of single requests answer within {delay} ms: wait that long before sending a second \
             copy"
        ));
    } else if delay != NO_HEDGE {
        t.set("hedge delay (ms)", delay);
    }
    let mut raced: Vec<i64> = Vec::new();
    for i in 0..first.len() {
        raced.push(hedged(first[i], second[i], delay));
    }

    let mut plane = t.plane("timeline", &input["plane"]);
    draw_timeline(&mut plane, &first, &second, delay, input["detail_from"].as_i64(), t);

    t.set("requests", n);
    let hedging = delay != NO_HEDGE;
    let rows: Vec<&str> = if hedging { vec!["without hedging", "with hedging"] } else { vec!["without hedging"] };
    let chart = t.plot("latency by percentile", &rows, "percentile", "milliseconds");
    t.note(format!(
        "The chart reads percentiles off all {n} requests: the point above 95 is the time within which 95% of them \
         were answered. The slow tail is the climb at the right-hand end"
    ));
    draw_percentiles(&chart, &first, &raced, hedging);

    let mut summary = t.table("summary", &rows, &["p50", "p95", "p99", "copies sent"]);
    summary.set(0, P50, percentile(&first, 50));
    summary.set(0, P95, percentile(&first, 95));
    summary.set(0, P99, percentile(&first, 99));
    summary.set(0, COPIES, n);
    if delay == NO_HEDGE {
        t.note(format!(
            "Half the requests answer within {} ms, but one in a hundred takes {} ms or more: the tail, not the \
             median, is what a user of many calls feels",
            percentile(&first, 50),
            percentile(&first, 99)
        ));
        return;
    }
    let mut extra = 0;
    let mut wasted = 0; // second copies sent during the slow period
    for i in 0..n {
        if first[i as usize] > delay {
            extra += 1;
            if slow_from <= i && i < slow_to {
                wasted += 1;
            }
        }
    }
    summary.set(1, P50, percentile(&raced, 50));
    summary.set(1, P95, percentile(&raced, 95));
    summary.set(1, P99, percentile(&raced, 99));
    summary.set(1, COPIES, n + extra);
    t.set("extra load", format!("{}%", (200 * extra + n) / (2 * n)));
    let before = percentile(&first, 50);
    let after = percentile(&raced, 50);
    let median =
        if after == before { format!("stays at {after} ms") } else { format!("goes from {before} ms to {after} ms") };
    t.note(format!(
        "{extra} second copies for {n} requests. The 99th percentile goes from {} ms to {} ms and the median {median}",
        percentile(&first, 99),
        percentile(&raced, 99)
    ));
    if wasted > 0 {
        t.note(format!(
            "{wasted} of the second copies went out during the slow period, when a second copy is as slow as the \
             first: they bought almost nothing and added load to a service already in trouble"
        ));
    }
}
