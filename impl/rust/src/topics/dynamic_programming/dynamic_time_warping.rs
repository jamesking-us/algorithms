//! Dynamic time warping: how alike two series are when either may run faster or slower in places.

use algoviz::prelude::*;

/// Match every sample of a with one or more samples of b, and the other way round, keeping both
/// in order, so that the total of |a[i] - b[j]| over the matched pairs is as small as possible.
/// Return the matched pairs (i, j) from first to last. Both series have at least one sample.
fn dynamic_time_warping(a: &[i64], b: &[i64], t: &Tracer) -> Vec<(usize, usize)> {
    let n = a.len();
    let m = b.len();
    // Draw a above b: x is the time, y the value, and a is lifted clear of b.
    let high = (*a.iter().max().unwrap()).max(*b.iter().max().unwrap());
    let lift = high + 2;
    let mut series = t.plane(
        "series",
        &Json::object(vec![
            ("x_min", Json::from(0)),
            ("x_max", Json::from(n.max(m).max(2) - 1)),
            ("y_min", Json::from(0)),
            ("y_max", Json::from(lift + high + 1)),
            ("x_label", Json::from("time")),
        ]),
    );
    let mut line: Vec<(f64, f64)> = Vec::new();
    for i in 0..n {
        series.add_with(i, a[i] + lift, if i == 0 { Some("a") } else { None }, "dot");
        line.push((i as f64, (a[i] + lift) as f64));
    }
    series.path("a", &line, false, None);
    line.clear();
    for j in 0..m {
        series.add_with(j, b[j], if j == 0 { Some("b") } else { None }, "dot");
        line.push((j as f64, b[j] as f64));
    }
    series.path("b", &line, false, None);

    // cost[i][j]: the cheapest warping of a[0..i] against b[0..j].
    let row_labels: Vec<String> = a.iter().map(|v| v.to_string()).collect();
    let col_labels: Vec<String> = b.iter().map(|v| v.to_string()).collect();
    let mut cost = t.table("cost", &row_labels, &col_labels);
    for i in 0..n {
        for j in 0..m {
            let apart = (a[i] - b[j]).abs();
            if i == 0 && j == 0 {
                cost.set(i, j, apart);
            } else if i == 0 {
                let left = cost.get(i, j - 1); // b runs on while a waits at its first sample
                cost.set(i, j, apart + left);
            } else if j == 0 {
                let above = cost.get(i - 1, j);
                cost.set(i, j, apart + above);
            } else {
                let diagonal = cost.get(i - 1, j - 1); // both move on
                let above = cost.get(i - 1, j); // a moves on, b waits
                let left = cost.get(i, j - 1); // b moves on, a waits
                cost.set(i, j, apart + diagonal.min(above).min(left));
            }
        }
    }
    t.set("distance", cost.value(n - 1, m - 1));

    // Walk back from the corner along the cheapest steps, and join each matched pair in the picture.
    let mut pairs = Vec::new();
    let mut i = n - 1;
    let mut j = m - 1;
    loop {
        cost.mark(i, j, "path");
        series.path(
            &format!("a{i}-b{j}"),
            &[(i as f64, (a[i] + lift) as f64), (j as f64, b[j] as f64)],
            false,
            "path",
        );
        pairs.push((i, j));
        if i == 0 && j == 0 {
            break;
        }
        if i == 0 {
            j -= 1;
        } else if j == 0 {
            i -= 1;
        } else {
            let diagonal = cost.value(i - 1, j - 1);
            let above = cost.value(i - 1, j);
            let left = cost.value(i, j - 1);
            if diagonal <= above && diagonal <= left {
                i -= 1;
                j -= 1;
            } else if above <= left {
                i -= 1;
            } else {
                j -= 1;
            }
        }
    }
    pairs.reverse();
    pairs
}

pub fn run(input: &Json, t: &Tracer) {
    dynamic_time_warping(&input["a"].as_i64_vec(), &input["b"].as_i64_vec(), t);
}
