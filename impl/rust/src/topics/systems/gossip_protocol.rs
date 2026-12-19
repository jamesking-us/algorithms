//! Gossip (epidemic) protocol: a rumour starts at one node. In every round each node that is still
//! spreading it tells a few neighbours chosen at random (push); in pull mode every node that has not
//! heard it asks a random neighbour. Nobody coordinates, yet on a well-connected network the rumour
//! reaches everyone in a number of rounds that grows like the logarithm of the size.

use algoviz::prelude::*;

/// Spread a rumour from source and return the round in which each node heard it (-1 if never).
/// mode is "push", "pull" or "push-pull". Each spreader pushes to `fanout` random neighbours a round;
/// with stop > 0, a spreader that finds it told someone who already knew loses interest with
/// probability 1 / stop.
#[allow(clippy::too_many_arguments)]
fn gossip(
    g: &TracedGraph,
    t: &Tracer,
    seed: u64,
    source: usize,
    mode: &str,
    fanout: i64,
    stop: i64,
    max_rounds: i64,
) -> Vec<i64> {
    let n = g.size();
    let mut neighbours: Vec<Vec<usize>> = vec![Vec::new(); n];
    for e in g.edges() {
        neighbours[e.u].push(e.v);
        neighbours[e.v].push(e.u);
    }
    let mut prng = Prng::new(seed);
    let push = mode != "pull";
    let pull = mode != "push";
    let mut heard = vec![-1i64; n]; // the round each node heard the rumour
    let mut spreading = vec![false; n];
    let chart = t.plot("informed", &["informed"], "round", "nodes");

    heard[source] = 0;
    spreading[source] = true;
    g.mark_node(source, "done");
    g.set_value(source, 0);
    let mut informed = 1;
    chart.add("informed", 0, informed);
    let mut rounds: i64 = 0;
    while informed < n && rounds < max_rounds {
        let anyone = spreading.iter().any(|&s| s);
        if !pull && !anyone {
            break; // nobody is telling the rumour any more
        }
        rounds += 1;
        t.set("round", rounds);
        let mut told = Vec::new(); // nodes that heard it this round; they spread it from the next round on
        if push {
            for u in 0..n {
                if !spreading[u] || neighbours[u].is_empty() {
                    continue;
                }
                for _ in 0..fanout {
                    let v = neighbours[u][prng.next_int(neighbours[u].len())];
                    g.inspect(u, v);
                    if heard[v] == -1 {
                        heard[v] = rounds;
                        told.push(v);
                        g.mark_edge(u, v, "tree");
                        g.mark_node(v, "frontier");
                        g.set_value(v, rounds);
                    } else if stop > 0 && prng.next_int(stop) == 0 {
                        spreading[u] = false; // it already knew: lose interest
                        g.mark_node(u, "visited");
                        break;
                    }
                }
            }
        }
        if pull {
            for v in 0..n {
                if heard[v] != -1 || neighbours[v].is_empty() {
                    continue;
                }
                let u = neighbours[v][prng.next_int(neighbours[v].len())];
                g.inspect(v, u);
                if heard[u] != -1 && heard[u] < rounds {
                    // u knew before this round began
                    heard[v] = rounds;
                    told.push(v);
                    g.mark_edge(u, v, "tree");
                    g.mark_node(v, "frontier");
                    g.set_value(v, rounds);
                }
            }
        }
        for &v in &told {
            spreading[v] = true;
            g.mark_node(v, "done");
        }
        informed += told.len();
        chart.add("informed", rounds, informed);
    }

    if informed == n {
        t.note(format!("Every node has heard the rumour after {rounds} rounds"));
    } else {
        t.note(format!("{} of {n} nodes have not heard the rumour", n - informed));
    }
    heard
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Informed");
    t.legend("frontier", "Just heard");
    t.legend("visited", "Lost interest");
    t.legend("tree", "Told");
    let g = t.graph("network", &input["graph"]);
    gossip(
        &g,
        t,
        input["seed"].as_u64(),
        input["source"].as_usize(),
        input["mode"].as_str(),
        input["fanout"].as_i64(),
        input["stop"].as_i64(),
        input["max_rounds"].as_i64(),
    );
}
