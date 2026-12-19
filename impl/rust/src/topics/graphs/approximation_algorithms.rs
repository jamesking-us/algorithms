//! Three approximation algorithms with proven guarantees, each compared with the exact optimum found by brute
//! force: vertex cover from a maximal matching (at most twice optimal), greedy set cover (within a factor
//! H(largest set) of optimal) and Christofides' tour for metric travelling salesman (at most 1.5 times optimal).

use algoviz::prelude::*;

/// The number to two decimal places without trailing zeros, written the same way in every language.
fn decimal(value: f64) -> String {
    let hundredths = (value.abs() * 100.0 + 0.5).floor() as i64;
    let mut text = (hundredths / 100).to_string();
    if hundredths % 100 != 0 {
        text += &format!(".{}", hundredths % 100 / 10);
        if hundredths % 10 != 0 {
            text += &(hundredths % 10).to_string();
        }
    }
    if value < 0.0 && hundredths > 0 { format!("-{text}") } else { text }
}

fn names<S: AsRef<str>>(labels: &[S]) -> String {
    let mut text = String::new();
    for (i, label) in labels.iter().enumerate() {
        text += if i > 0 { ", " } else { "" };
        text += label.as_ref();
    }
    text
}

fn popcount(mut mask: u64) -> usize {
    let mut count = 0;
    while mask != 0 {
        count += (mask & 1) as usize;
        mask >>= 1;
    }
    count
}

// -- Vertex cover ----------------------------------------------------------------------------------

/// Walk the edges; whenever neither end of an edge is covered yet, take both ends. Returns the cover.
fn matching_cover(g: &TracedGraph, t: &Tracer) -> Vec<usize> {
    let mut covered = vec![false; g.size()];
    let mut cover = Vec::new();
    for e in g.edges() {
        g.inspect(e.u, e.v);
        if !covered[e.u] && !covered[e.v] {
            covered[e.u] = true;
            covered[e.v] = true;
            cover.push(e.u);
            cover.push(e.v);
            g.mark_edge(e.u, e.v, "path"); // no other taken edge shares an end with this one
            g.mark_node(e.u, "done");
            g.mark_node(e.v, "done");
            t.set("cover", cover.len());
        } else {
            g.mark_edge(e.u, e.v, "visited"); // already covered by an end taken earlier
        }
    }
    cover
}

/// The smallest set of nodes touching every edge, by trying every set in order of size.
fn smallest_cover(n: usize, edges: &[Edge]) -> Vec<usize> {
    let mut best: Vec<usize> = (0..n).collect();
    for mask in 0u64..(1 << n) {
        if popcount(mask) >= best.len() {
            continue;
        }
        let mut covers = true;
        for e in edges {
            if (mask >> e.u) & 1 == 0 && (mask >> e.v) & 1 == 0 {
                covers = false;
            }
        }
        if covers {
            best.clear();
            for u in 0..n {
                if (mask >> u) & 1 != 0 {
                    best.push(u);
                }
            }
        }
    }
    best
}

fn vertex_cover(input: &Json, t: &Tracer) {
    t.legend("path", "Taken edge");
    t.legend("done", "In the cover");
    t.legend("visited", "Already covered");
    t.legend("target", "In a smallest cover");
    let g = t.graph("g", &input["graph"]);
    t.note("Take any edge with neither end covered, and put both its ends in the cover");
    let cover = matching_cover(&g, t);
    let size = cover.len();
    let taken = (size / 2).to_string();
    t.note(format!(
        "The {taken} taken edges share no ends, so any cover needs a different node for each of them: at least {taken} nodes. This cover has {size}, so it is at most twice the smallest"
    ));
    let best = smallest_cover(g.size(), g.edges());
    let mut labels = Vec::new();
    for &u in &best {
        g.mark_node(u, "target");
        labels.push(g.label(u).to_string());
    }
    let smallest = best.len();
    t.set("smallest cover", smallest);
    t.note(format!(
        "Trying every set of nodes finds a smallest cover: {}, {} nodes. The ratio is {}",
        names(&labels),
        smallest,
        decimal(size as f64 / smallest as f64)
    ));
}

// -- Set cover -------------------------------------------------------------------------------------

/// Repeatedly take the set that covers the most elements not yet covered. Returns the sets taken.
fn greedy_set_cover(table: &mut TracedGrid, members: &[Vec<usize>], elements: usize, t: &Tracer) -> Vec<usize> {
    let count = members.len();
    let new_col = elements; // the column that counts each set's uncovered elements
    let mut covered = vec![false; elements];
    let mut taken = vec![false; count];
    let mut chosen = Vec::new();
    let mut remaining = elements;
    while remaining > 0 {
        let mut best = 0;
        let mut best_gain = 0;
        for s in 0..count {
            if taken[s] {
                continue;
            }
            let mut gain = 0;
            for &e in &members[s] {
                if !covered[e] {
                    gain += 1;
                }
            }
            table.set(s, new_col, gain);
            if gain > best_gain {
                best = s;
                best_gain = gain;
            }
        }
        taken[best] = true;
        chosen.push(best);
        table.mark(best, new_col, "target");
        for &e in &members[best] {
            table.mark(best, e, "path");
            if !covered[e] {
                covered[e] = true;
                remaining -= 1;
                for s in 0..count {
                    if s != best && members[s].contains(&e) {
                        table.mark(s, e, "rejected"); // covered now: it no longer counts for this set
                    }
                }
            }
        }
        t.set("sets taken", chosen.len());
        t.set("uncovered", remaining);
    }
    chosen
}

/// The fewest sets whose union is everything, by trying every choice of sets.
fn smallest_set_cover(members: &[Vec<usize>], elements: usize) -> Vec<usize> {
    let count = members.len();
    let mut best: Vec<usize> = (0..count).collect();
    for mask in 0u64..(1 << count) {
        if popcount(mask) >= best.len() {
            continue;
        }
        let mut covered = vec![false; elements];
        let mut reached = 0;
        for s in 0..count {
            if (mask >> s) & 1 == 0 {
                continue;
            }
            for &e in &members[s] {
                if !covered[e] {
                    covered[e] = true;
                    reached += 1;
                }
            }
        }
        if reached == elements {
            best.clear();
            for s in 0..count {
                if (mask >> s) & 1 != 0 {
                    best.push(s);
                }
            }
        }
    }
    best
}

fn set_cover(input: &Json, t: &Tracer) {
    t.legend("target", "Taken");
    t.legend("path", "Covered by a taken set");
    t.legend("rejected", "Already covered");
    let elements = input["elements"].as_usize();
    let sets = &input["sets"];
    let mut labels = Vec::new();
    let mut members = Vec::new();
    for s in sets.as_array() {
        labels.push(s["name"].as_str().to_string());
        let mut items = Vec::new();
        for e in s["items"].as_array() {
            items.push(e.as_usize() - 1);
        }
        members.push(items);
    }
    let mut columns: Vec<String> = (0..elements).map(|e| (e + 1).to_string()).collect();
    columns.push("new".to_string());
    let mut table = t.table("sets", &labels, &columns);
    for s in 0..members.len() {
        for &e in &members[s] {
            table.set(s, e, 1);
        }
    }
    t.note("Each round, count the uncovered elements in every set and take the set with the most");
    let chosen = greedy_set_cover(&mut table, &members, elements, t);
    let best = smallest_set_cover(&members, elements);
    let mut largest = 0;
    for m in &members {
        largest = largest.max(m.len());
    }
    let mut bound = 0.0;
    for k in 1..=largest {
        bound += 1.0 / k as f64;
    }
    t.set("smallest cover", best.len());
    let chosen_names: Vec<&str> = chosen.iter().map(|&s| labels[s].as_str()).collect();
    let best_names: Vec<&str> = best.iter().map(|&s| labels[s].as_str()).collect();
    t.note(format!(
        "Greedy took {} sets: {}. Trying every choice finds {}: {}. The guarantee is a factor of at most 1 + 1/2 + ... + 1/{} = {}",
        chosen.len(),
        names(&chosen_names),
        best.len(),
        names(&best_names),
        largest,
        decimal(bound)
    ));
}

// -- Christofides ----------------------------------------------------------------------------------

type Points = Vec<(i64, i64)>;
type Pairs = Vec<(usize, usize)>;

/// City-block distance: a metric, so every detour is at least as long as the direct route.
fn distance(points: &Points, a: usize, b: usize) -> i64 {
    (points[a].0 - points[b].0).abs() + (points[a].1 - points[b].1).abs()
}

/// Prim's minimum spanning tree from point 0, as (parent, child) pairs in the order they join.
fn spanning_tree(points: &Points) -> Pairs {
    let n = points.len();
    let mut joined = vec![false; n];
    let mut key = vec![-1i64; n]; // the shortest link from the tree to each point, or -1
    let mut parent: Vec<Option<usize>> = vec![None; n];
    key[0] = 0;
    let mut order = Pairs::new();
    for _step in 0..n {
        let mut u: Option<usize> = None;
        for v in 0..n {
            if !joined[v] && key[v] >= 0 && u.is_none_or(|u| key[v] < key[u]) {
                u = Some(v);
            }
        }
        let u = u.unwrap();
        joined[u] = true;
        if let Some(p) = parent[u] {
            order.push((p, u));
        }
        for v in 0..n {
            let d = distance(points, u, v);
            if !joined[v] && (key[v] < 0 || d < key[v]) {
                key[v] = d;
                parent[v] = Some(u);
            }
        }
    }
    order
}

/// The pairing of the odd points with the least total distance, by trying every pairing.
fn best_matching(points: &Points, odd: &[usize]) -> Pairs {
    if odd.is_empty() {
        return Pairs::new();
    }
    let first = odd[0];
    let mut best = Pairs::new();
    let mut best_length = -1;
    for k in 1..odd.len() {
        let mut others = Vec::new();
        for i in 1..odd.len() {
            if i != k {
                others.push(odd[i]);
            }
        }
        let rest = best_matching(points, &others);
        let mut length = distance(points, first, odd[k]);
        for &(a, b) in &rest {
            length += distance(points, a, b);
        }
        if best_length == -1 || length < best_length {
            best_length = length;
            best = vec![(first, odd[k])];
            best.extend_from_slice(&rest);
        }
    }
    best
}

/// Hierholzer's algorithm: a closed walk from point 0 that uses every link exactly once.
fn euler_circuit(n: usize, links: &Pairs) -> Vec<usize> {
    let mut around: Vec<Vec<usize>> = vec![Vec::new(); n]; // the links at each point, by number
    for (k, &(a, b)) in links.iter().enumerate() {
        around[a].push(k);
        around[b].push(k);
    }
    let mut used = vec![false; links.len()];
    let mut next_link = vec![0; n];
    let mut stack = vec![0];
    let mut circuit = Vec::new();
    while let Some(&u) = stack.last() {
        while next_link[u] < around[u].len() && used[around[u][next_link[u]]] {
            next_link[u] += 1;
        }
        if next_link[u] == around[u].len() {
            circuit.push(u);
            stack.pop();
        } else {
            let k = around[u][next_link[u]];
            used[k] = true;
            stack.push(if links[k].0 == u { links[k].1 } else { links[k].0 });
        }
    }
    circuit.reverse();
    circuit
}

fn tour_length(points: &Points, tour: &[usize]) -> i64 {
    let mut length = 0;
    for i in 0..tour.len() {
        length += distance(points, tour[i], tour[(i + 1) % tour.len()]);
    }
    length
}

fn permute(points: &Points, order: &mut Vec<usize>, k: usize, best: &mut i64) {
    if k == order.len() {
        let mut tour = vec![0];
        tour.extend_from_slice(order);
        let length = tour_length(points, &tour);
        if *best == -1 || length < *best {
            *best = length;
        }
        return;
    }
    for i in k..order.len() {
        order.swap(k, i);
        permute(points, order, k + 1, best);
        order.swap(k, i);
    }
}

/// The length of the shortest tour, by trying every order of the points after the first.
fn shortest_tour(points: &Points) -> i64 {
    let mut order: Vec<usize> = (1..points.len()).collect();
    let mut best = -1;
    permute(points, &mut order, 0, &mut best);
    best
}

fn contains(pairs: &Pairs, a: usize, b: usize) -> bool {
    pairs.iter().any(|&(x, y)| (x == a && y == b) || (x == b && y == a))
}

fn christofides(input: &Json, t: &Tracer) {
    t.legend("tree", "Spanning tree");
    t.legend("frontier", "Odd degree");
    t.legend("path", "Matching");
    t.legend("done", "Tour");
    let mut points = Points::new();
    for p in input["points"].as_array() {
        points.push((p[0].as_i64(), p[1].as_i64()));
    }
    let n = points.len();
    let size = input["size"].as_i64();
    let mut g = t.empty_graph("g", false);
    for p in 0..n {
        g.add_node_at(
            &((b'A' + p as u8) as char).to_string(),
            0.05 + 0.9 * points[p].0 as f64 / size as f64,
            0.05 + 0.9 * points[p].1 as f64 / size as f64,
        );
    }
    t.note("Distances are city-block distances, which obey the triangle inequality. Step 1: a minimum spanning tree");
    let tree = spanning_tree(&points);
    let mut tree_weight = 0;
    let mut degree = vec![0; n];
    for &(a, b) in &tree {
        g.add_weighted_edge(a, b, distance(&points, a, b));
        g.mark_edge(a, b, "tree");
        tree_weight += distance(&points, a, b);
        degree[a] += 1;
        degree[b] += 1;
    }
    t.set("tree", tree_weight);
    let mut odd = Vec::new();
    for p in 0..n {
        if degree[p] % 2 == 1 {
            odd.push(p);
        }
    }
    for &p in &odd {
        g.mark_node(p, "frontier");
    }
    t.note(format!(
        "Step 2: {} points have odd degree. Pair them up as cheaply as possible (tried every pairing)",
        odd.len()
    ));
    let matching = best_matching(&points, &odd);
    let mut matching_weight = 0;
    let mut doubled = Pairs::new(); // tree edges that the matching uses a second time
    for &(a, b) in &matching {
        let d = distance(&points, a, b);
        matching_weight += d;
        if contains(&tree, a, b) {
            g.label_edge(a, b, &format!("{d} x2")); // the tree edge is used twice
            doubled.push((a, b));
        } else {
            g.add_weighted_edge(a, b, d);
            g.mark_edge(a, b, "path");
        }
    }
    t.set("matching", matching_weight);
    let mut links = tree.clone();
    links.extend_from_slice(&matching);
    let circuit = euler_circuit(n, &links);
    let mut walk = t.symbol_list("Euler tour");
    t.note("Step 3: now every point has even degree, so one closed walk uses every edge once");
    for &p in &circuit {
        walk.append(g.label(p));
    }
    t.note("Step 4: follow the walk, skipping points already visited. By the triangle inequality a shortcut is never longer");
    let mut tour_list = t.symbol_list("tour");
    let mut seen = vec![false; n];
    let mut tour = Vec::new();
    for &p in &circuit[..circuit.len() - 1] {
        if !seen[p] {
            seen[p] = true;
            tour.push(p);
            tour_list.append(g.label(p));
            g.mark_node(p, "done");
        }
    }
    let mut in_tour = vec![vec![false; n]; n];
    for i in 0..n {
        let a = tour[i];
        let b = tour[(i + 1) % n];
        in_tour[a][b] = true;
        in_tour[b][a] = true;
    }
    let drawn: Vec<(usize, usize)> = g.edges().iter().map(|e| (e.u, e.v)).collect();
    for (u, v) in drawn {
        if in_tour[u][v] {
            in_tour[u][v] = false; // drawn already
            in_tour[v][u] = false;
            g.mark_edge(u, v, "done");
            if contains(&doubled, u, v) {
                g.clear_edge_label(u, v);
            }
        } else {
            g.remove_edge(u, v);
        }
    }
    for i in 0..n {
        let a = tour[i];
        let b = tour[(i + 1) % n];
        if in_tour[a][b] {
            in_tour[a][b] = false;
            in_tour[b][a] = false;
            g.add_weighted_edge(a, b, distance(&points, a, b));
            g.mark_edge(a, b, "done");
        }
    }
    let length = tour_length(&points, &tour);
    t.set("tour", length);
    let best = shortest_tour(&points);
    t.set("shortest tour", best);
    t.note(format!(
        "The tree weighs at most the shortest tour ({}), the matching at most half of it, so the tour, {}, is at most 1.5 times the shortest. Trying every order: ratio {}",
        best,
        length,
        decimal(length as f64 / best as f64)
    ));
}

pub fn run(input: &Json, t: &Tracer) {
    let problem = input["problem"].as_str();
    if problem == "vertex cover" {
        vertex_cover(input, t);
    } else if problem == "set cover" {
        set_cover(input, t);
    } else {
        christofides(input, t);
    }
}
