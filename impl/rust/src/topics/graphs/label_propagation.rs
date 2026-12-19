//! Label propagation: every node keeps taking the label most common among its neighbours, until the labels settle into communities.

use algoviz::prelude::*;

const MAX_ROUNDS: i64 = 10;
/// How the communities are coloured at the end.
const COLOURS: [&str; 6] = ["done", "path", "visited", "pivot", "frontier", "target"];

/// The labels that the most neighbours of u carry, smallest first. Empty if u has no neighbours.
fn most_common(g: &TracedGraph, label: &[usize], u: usize) -> Vec<usize> {
    let mut count = vec![0; g.size()];
    for v in g.neighbors(u) {
        count[label[v]] += 1;
    }
    let best = *count.iter().max().unwrap();
    let mut labels = Vec::new();
    for l in 0..g.size() {
        if best > 0 && count[l] == best {
            labels.push(l);
        }
    }
    labels
}

/// Whether every node already carries one of the labels most common among its neighbours. Untraced.
fn settled(g: &TracedGraph, label: &[usize]) -> bool {
    for u in 0..g.size() {
        let mut count = vec![0; g.size()];
        for e in g.edges() {
            if e.u == u {
                count[label[e.v]] += 1;
            } else if e.v == u {
                count[label[e.u]] += 1;
            }
        }
        let best = *count.iter().max().unwrap();
        if best > 0 && count[label[u]] < best {
            return false;
        }
    }
    true
}

/// Give each community a colour, in order of its lowest-numbered node.
fn colour_communities(g: &TracedGraph, t: &Tracer, label: &[usize]) {
    let mut seen: Vec<usize> = Vec::new();
    for v in 0..g.size() {
        if !seen.contains(&label[v]) {
            seen.push(label[v]);
            if seen.len() <= COLOURS.len() {
                t.legend(COLOURS[seen.len() - 1], &format!("Community {}", seen.len()));
            }
        }
        let k = seen.iter().position(|&l| l == label[v]).unwrap();
        if k < COLOURS.len() {
            g.mark_node(v, COLOURS[k]);
        }
    }
    t.set("communities", seen.len());
}

/// Return a community label for every node of an undirected graph: the number of the node it came from.
fn label_propagation(g: &TracedGraph, t: &Tracer, prng: &mut Prng) -> Vec<usize> {
    let n = g.size();
    let mut label = vec![0; n]; // every node starts in a community of its own
    for v in 0..n {
        label[v] = v;
        g.set_value(v, v);
    }
    let mut inside = vec![false; g.edges().len()]; // which edges are shown as joining two nodes of one community
    let mut order: Vec<usize> = (0..n).collect();
    let mut stable = false;
    for round in 1..=MAX_ROUNDS {
        t.set("round", round);
        prng.shuffle(&mut order); // a fresh random order each round, so that no node always speaks last
        let mut names = String::new();
        for (i, &u) in order.iter().enumerate() {
            if i > 0 {
                names += " ";
            }
            names += g.label(u);
        }
        t.set("order", names);
        for &u in &order {
            g.mark_node(u, "active");
            let best = most_common(g, &label, u);
            if !best.is_empty() {
                // A tie is settled at random.
                let choice = if best.len() == 1 { best[0] } else { best[prng.next_int(best.len())] };
                if choice != label[u] {
                    label[u] = choice;
                    g.set_value(u, choice);
                }
            }
            g.mark_node(u, "idle");
        }
        for (k, e) in g.edges().iter().enumerate() {
            let same = label[e.u] == label[e.v];
            if inside[k] != same {
                inside[k] = same;
                g.mark_edge(e.u, e.v, if same { "tree" } else { "idle" });
            }
        }
        if settled(g, &label) {
            t.note(format!("After round {round} every node has a label that most of its neighbours share: stop"));
            stable = true;
            break;
        }
    }
    if !stable {
        t.note(format!("Still not settled after {MAX_ROUNDS} rounds: stop anyway"));
    }
    colour_communities(g, t, &label);
    label
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("tree", "Inside a community");
    let g = t.graph("g", &input["graph"]);
    let mut prng = Prng::new(input["seed"].as_u64());
    label_propagation(&g, t, &mut prng);
}
