//! PageRank: a page is important if important pages link to it. Repeat the sharing-out until the ranks settle.

use algoviz::prelude::*;

const DAMPING: f64 = 0.85; // the share of a page's rank that follows its links; the rest is spread over all pages
const TOLERANCE: f64 = 0.001; // stop when a round changes the ranks by less than this in total
const MAX_ROUNDS: i64 = 100;

/// Return the rank of every page. The ranks are positive and add up to 1.
fn pagerank(g: &TracedGraph, t: &Tracer) -> Vec<f64> {
    let n = g.size();
    let mut links: Vec<Vec<usize>> = vec![Vec::new(); n]; // the pages each page links to
    for edge in g.edges() {
        links[edge.u].push(edge.v);
    }
    for u in 0..n {
        if links[u].is_empty() {
            t.note(format!(
                "{} links to nothing. Its rank is shared among all pages, as if it linked to every one",
                g.label(u)
            ));
        }
    }

    let nf = n as f64;
    let mut rank = vec![1.0 / nf; n];
    for u in 0..n {
        g.set_value(u, rank[u]);
    }
    let chart = t.plot("change", &["total change"], "round", "total change");
    t.set("tolerance", TOLERANCE);
    let mut rounds = 0;
    let mut change = 1.0;
    while change >= TOLERANCE && rounds < MAX_ROUNDS {
        rounds += 1;
        t.set("round", rounds);
        let mut stranded = 0.0; // rank held by pages with no links
        for u in 0..n {
            if links[u].is_empty() {
                stranded += rank[u];
            }
        }
        // Every page starts the round with the same small amount, whoever links to it.
        let share = (1.0 - DAMPING) / nf + DAMPING * stranded / nf;
        let mut new_rank = vec![share; n];
        for u in 0..n {
            if !links[u].is_empty() {
                let gift = DAMPING * rank[u] / links[u].len() as f64;
                for &v in &links[u] {
                    if rounds == 1 {
                        g.inspect(u, v);
                    }
                    new_rank[v] += gift;
                }
            }
        }

        change = 0.0;
        for u in 0..n {
            change += (new_rank[u] - rank[u]).abs();
            rank[u] = new_rank[u];
            g.set_value(u, rank[u]);
        }
        chart.add("total change", rounds, change);
    }

    if change < TOLERANCE {
        t.note(format!(
            "The last round moved less than the tolerance in total: the ranks have settled after {rounds} rounds"
        ));
    }
    rank
}

pub fn run(input: &Json, t: &Tracer) {
    let g = t.graph("g", &input["graph"]);
    pagerank(&g, t);
}
