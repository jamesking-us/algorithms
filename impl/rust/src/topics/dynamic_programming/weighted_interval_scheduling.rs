//! Weighted interval scheduling: the most valuable set of jobs of which no two overlap.

use algoviz::prelude::*;

const FROM: usize = 0; // the columns of the table
const TO: usize = 1;
const VALUE: usize = 2;
const BEFORE: usize = 3;
const BEST: usize = 4;

/// Jobs are named A, B, C, ... in input order.
fn name(k: usize) -> String {
    ((b'A' + k as u8) as char).to_string()
}

/// Draw the job in table row `row` as a bar from its start to its finish, row 1 at the top.
fn draw(timeline: &TracedPlane, order: &[usize], row: usize, n: usize, start: i64, finish: i64, state: Option<&str>) {
    let y = (n + 1 - row) as f64;
    timeline.path(
        &name(order[row - 1]),
        &[(start as f64, y), (finish as f64, y)],
        false,
        state,
    );
}

/// Return the indices of a set of jobs of greatest total value of which no two overlap.
/// There is at least one job, and every job finishes after it starts. One may start at the
/// moment another finishes.
fn schedule(starts: &[i64], finishes: &[i64], values: &[i64], t: &Tracer) -> Vec<usize> {
    let n = starts.len();
    let mut order: Vec<usize> = (0..n).collect();
    // Earliest finish first; ties stay in input order.
    order.sort_by_key(|&i| finishes[i]);
    let mut names = vec!["none".to_string()];
    for &k in &order {
        names.push(name(k));
    }
    let mut jobs = t.table("jobs", &names, &["from", "to", "value", "p", "best"]);
    let last = *finishes.iter().max().unwrap();
    let mut timeline = t.plane(
        "timeline",
        &Json::object(vec![
            ("x_min", Json::from(0)),
            ("x_max", Json::from(last)),
            ("y_min", Json::from(0)),
            ("y_max", Json::from(n + 1)),
            ("x_label", Json::from("time")),
        ]),
    );
    for row in 1..=n {
        let k = order[row - 1];
        jobs.set(row, FROM, starts[k]);
        jobs.set(row, TO, finishes[k]);
        jobs.set(row, VALUE, values[k]);
        timeline.add_with(starts[k], n + 1 - row, name(k).as_str(), "dot");
        draw(&timeline, &order, row, n, starts[k], finishes[k], None);
    }
    jobs.set(0, BEST, 0); // no jobs at all are worth nothing

    for j in 1..=n {
        let start = jobs.get(j, FROM);
        draw(&timeline, &order, j, n, start, jobs.value(j, TO), Some("active"));
        timeline.path(
            "start",
            &[(start as f64, 0.0), (start as f64, (n + 1) as f64)],
            false,
            "pivot",
        );
        // p(j): the last row whose job is over by the time job j starts. The "to" column is sorted.
        let mut p = 0;
        let mut lo: i64 = 1;
        let mut hi: i64 = j as i64 - 1;
        while lo <= hi {
            let mid = (lo + hi) / 2;
            if jobs.get(mid, TO) <= start {
                p = mid;
                lo = mid + 1;
            } else {
                hi = mid - 1;
            }
        }
        jobs.set(j, BEFORE, p);
        let value = jobs.get(j, VALUE);
        let with_j = jobs.get(p, BEST); // job j, then the best of rows 1..p
        let without_j = jobs.get(j - 1, BEST); // the best of rows 1..j-1
        jobs.set(j, BEST, (value + with_j).max(without_j));
        draw(&timeline, &order, j, n, start, jobs.value(j, TO), None);
    }
    timeline.path("start", &[], false, None);
    t.set("best", jobs.value(n, BEST));

    // Walk back from the last row. Take job j if it is worth taking, then jump to p(j).
    let mut chosen = Vec::new();
    let mut j = n;
    while j > 0 {
        let p = jobs.value(j, BEFORE) as usize;
        if jobs.value(j, VALUE) + jobs.value(p, BEST) >= jobs.value(j - 1, BEST) {
            chosen.push(order[j - 1]);
            jobs.mark(j, BEST, "path");
            draw(
                &timeline,
                &order,
                j,
                n,
                jobs.value(j, FROM),
                jobs.value(j, TO),
                Some("path"),
            );
            for k in (p + 1..j).rev() {
                // rows p+1..j-1 all overlap job j
                jobs.mark(k, BEST, "rejected");
                draw(
                    &timeline,
                    &order,
                    k,
                    n,
                    jobs.value(k, FROM),
                    jobs.value(k, TO),
                    Some("rejected"),
                );
            }
            j = p;
        } else {
            jobs.mark(j, BEST, "rejected");
            draw(
                &timeline,
                &order,
                j,
                n,
                jobs.value(j, FROM),
                jobs.value(j, TO),
                Some("rejected"),
            );
            j -= 1;
        }
    }
    chosen.reverse();
    chosen
}

pub fn run(input: &Json, t: &Tracer) {
    schedule(
        &input["starts"].as_i64_vec(),
        &input["finishes"].as_i64_vec(),
        &input["values"].as_i64_vec(),
        t,
    );
}
