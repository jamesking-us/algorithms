//! Integer partitions: count the ways to write n as a sum with the p(n, k) table, then list them, largest parts first.

use algoviz::prelude::*;

type Partitions = Vec<Vec<i64>>;

/// Fill p(m, k), the number of partitions of m into parts no larger than k, for k <= m <= n.
fn count_partitions(p: &mut TracedGrid, n: i64) -> i64 {
    p.set(0, 0, 1); // zero has one partition: the empty sum
    for m in 1..=n {
        p.set(m, 0, 0); // a positive number cannot be made from no parts
        for k in 1..=m {
            // Either no part is as large as k, or one part is k and the rest is a partition of m - k.
            let without = p.get(m, k - 1);
            let rest = m - k;
            let with_k = p.get(rest, k.min(rest));
            p.set(m, k, without + with_k);
        }
    }
    p.mark(n, n, "path");
    p.value(n, n)
}

/// Every way to finish the partition in `picked`: parts summing to `rest`, none larger than `largest`.
fn generate(
    p: &TracedGrid,
    t: &Tracer,
    parts: &mut TracedStack<i64>,
    picked: &mut Vec<i64>,
    rest: i64,
    largest: i64,
    found: &mut Partitions,
) {
    t.enter("partitions", &[("rest", rest.into()), ("largest", largest.into())]);
    p.get(rest, largest); // how many partitions this call will list
    if rest == 0 {
        found.push(picked.clone());
        t.set("partitions listed", found.len());
        let mut latest = String::new();
        for (i, part) in picked.iter().enumerate() {
            latest += &format!("{}{}", if i > 0 { " + " } else { "" }, part);
        }
        t.set("latest", latest);
    }
    for part in (1..=largest).rev() {
        // Try the biggest next part first: that gives reverse lexicographic order.
        picked.push(part);
        parts.push(part);
        let remaining = rest - part;
        generate(p, t, parts, picked, remaining, part.min(remaining), found);
        picked.pop();
        parts.pop();
    }
    t.exit();
}

/// Return every partition of n, each as its parts from largest to smallest, in reverse lexicographic order.
fn integer_partitions(t: &Tracer, n: i64) -> Partitions {
    let rows: Vec<String> = (0..=n).map(|m| format!("m={m}")).collect();
    let cols: Vec<String> = (0..=n).map(|m| format!("k={m}")).collect();
    let mut p = t.table("counts", &rows, &cols); // counts[m][k] is p(m, k)
    t.legend("path", "p(n): the number of partitions");
    count_partitions(&mut p, n);
    let mut parts = t.stack("parts");
    let mut found = Partitions::new();
    let mut picked = Vec::new();
    generate(&p, t, &mut parts, &mut picked, n, n, &mut found);
    found
}

pub fn run(input: &Json, t: &Tracer) {
    integer_partitions(t, input["n"].as_i64());
}
