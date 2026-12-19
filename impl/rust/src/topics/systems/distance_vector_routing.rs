//! Distance-vector routing: every router keeps its best known distance to every destination and the
//! neighbour that route goes through. In each round, routers whose distances changed send their whole
//! vector to their neighbours, and each router that hears something recomputes every distance as the
//! cheapest link cost plus that neighbour's distance (Bellman-Ford, run by the routers themselves).
//! Good news spreads quickly; after a link fails, routers can count to infinity, which is capped.

use algoviz::prelude::*;

type Table = Vec<Vec<i64>>;

/// A link change: at the start of round `round`, link u-v gets the new cost.
struct Change {
    round: i64,
    u: usize,
    v: usize,
    cost: i64,
}

/// The vector router u sends to neighbour v. With poisoned reverse, u tells v that destinations it
/// reaches through v are unreachable, so v never routes back through u.
fn advertisement(dist: &Table, via: &Table, u: usize, v: usize, infinity: i64, poisoned_reverse: bool) -> Vec<i64> {
    let mut vector = dist[u].clone();
    if poisoned_reverse {
        for d in 0..vector.len() {
            if d != u && via[u][d] == v as i64 {
                vector[d] = infinity;
            }
        }
    }
    vector
}

/// Show whether edge u-v carries a route to the watched destination: one way, both ways (a loop), or
/// not at all.
fn mark_route(g: &TracedGraph, via: &Table, watch: usize, u: usize, v: usize) {
    let there = via[u][watch] == v as i64;
    let back = via[v][watch] == u as i64;
    g.mark_edge(
        u,
        v,
        if there && back {
            "path"
        } else if there || back {
            "tree"
        } else {
            "idle"
        },
    );
}

/// Run rounds until no router's vector changes and no link change is left, or max_rounds. A cost of
/// `infinity` takes a link down. Return every router's final distances.
fn distance_vector(
    g: &mut TracedGraph,
    t: &Tracer,
    infinity: i64,
    watch: usize,
    changes: &[Change],
    poisoned_reverse: bool,
    max_rounds: i64,
) -> Table {
    let n = g.size();
    let labels: Vec<String> = (0..n).map(|u| g.label(u).to_string()).collect();
    let mut table = t.table("distances", &labels, &labels); // row u: router u's distance to each destination
    let mut neighbours: Vec<Vec<usize>> = vec![Vec::new(); n];
    for e in g.edges() {
        neighbours[e.u].push(e.v);
        neighbours[e.v].push(e.u);
    }
    let mut dist: Table = vec![vec![infinity; n]; n];
    let mut via: Table = vec![vec![-1; n]; n]; // next hop of each route
    // heard[u][v]: v's last vector to u, empty if v has said nothing yet.
    let mut heard: Vec<Table> = vec![vec![Vec::new(); n]; n];
    for u in 0..n {
        dist[u][u] = 0;
        via[u][u] = u as i64;
        table.set(u, u, 0);
    }
    g.mark_node(watch, "target");
    g.set_value(watch, 0);

    let mut advertise: Vec<usize> = (0..n).collect(); // at first every router sends its vector
    let mut marked: Vec<(usize, usize)> = Vec::new(); // cells that changed in the last round
    let mut rounds: i64 = 0;
    let mut next_change = 0;
    while rounds < max_rounds {
        if advertise.is_empty() {
            if next_change == changes.len() {
                t.note(format!("No vector changed in round {rounds}: the tables have converged"));
                return dist;
            }
            t.note(format!("No vector changed in round {rounds}: the tables have converged, until a link changes"));
            rounds = rounds.max(changes[next_change].round - 1);
        }
        rounds += 1;
        t.set("round", rounds);
        let mut hears = vec![false; n]; // routers that must recompute

        while next_change < changes.len() && changes[next_change].round <= rounds {
            let change = &changes[next_change];
            next_change += 1;
            let u = change.u;
            let v = change.v;
            g.set_weight(u, v, change.cost);
            if change.cost >= infinity {
                g.label_edge(u, v, "down");
                t.note(format!("The link {}-{} goes down", labels[u], labels[v]));
            } else {
                g.clear_edge_label(u, v);
                t.note(format!("The link {}-{} now costs {}", labels[u], labels[v], change.cost));
            }
            hears[u] = true;
            hears[v] = true;
            for w in [u, v] {
                if !advertise.contains(&w) {
                    advertise.push(w); // tell the new neighbour, if it is one, what it can reach
                }
            }
            advertise.sort();
        }

        for &u in &advertise {
            for &v in &neighbours[u] {
                if g.weight(u, v) < infinity as f64 {
                    g.inspect(u, v);
                    heard[v][u] = advertisement(&dist, &via, u, v, infinity, poisoned_reverse);
                    hears[v] = true;
                }
            }
        }

        for &(r, c) in &marked {
            table.mark(r, c, if dist[r][c] >= infinity { "rejected" } else { "idle" });
        }
        marked.clear();
        advertise.clear();
        for u in 0..n {
            if !hears[u] {
                continue;
            }
            let mut changed = false;
            for d in 0..n {
                if d == u {
                    continue;
                }
                let mut best = infinity;
                let mut hop: i64 = -1;
                for &v in &neighbours[u] {
                    let cost = g.weight(u, v) as i64;
                    if cost >= infinity || heard[u][v].is_empty() {
                        continue; // the link is down, or v has said nothing yet
                    }
                    let candidate = (cost + heard[u][v][d]).min(infinity);
                    if candidate < best {
                        best = candidate;
                        hop = v as i64;
                    }
                }
                if best == dist[u][d] && hop == via[u][d] {
                    continue;
                }
                let old = via[u][d];
                dist[u][d] = best;
                via[u][d] = hop;
                changed = true;
                table.set(u, d, best);
                table.mark(u, d, "frontier");
                marked.push((u, d));
                if d == watch {
                    g.set_value(u, best);
                    if old != hop && old >= 0 {
                        mark_route(g, &via, watch, u, old as usize);
                    }
                    if old != hop && hop >= 0 {
                        mark_route(g, &via, watch, u, hop as usize);
                    }
                }
            }
            if changed {
                advertise.push(u);
            }
        }
    }
    t.note(format!("Stopped after {max_rounds} rounds"));
    dist
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Changed");
    t.legend("rejected", "Unreachable");
    t.legend("tree", "Route");
    t.legend("path", "Routing loop");
    t.legend("target", "Destination");
    let mut g = t.graph("network", &input["graph"]);
    let changes: Vec<Change> = input["changes"]
        .as_array()
        .iter()
        .map(|change| Change {
            round: change[0].as_i64(),
            u: change[1].as_usize(),
            v: change[2].as_usize(),
            cost: change[3].as_i64(),
        })
        .collect();
    distance_vector(
        &mut g,
        t,
        input["infinity"].as_i64(),
        input["watch"].as_usize(),
        &changes,
        input["poisoned_reverse"].as_bool(),
        input["max_rounds"].as_i64(),
    );
}
