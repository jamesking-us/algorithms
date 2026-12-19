//! Myers diff: the shortest edit script that turns sequence a into sequence b. In the edit graph a
//! step right deletes a character of a, a step down inserts a character of b, and a diagonal step
//! keeps a character the two share and costs nothing. For D = 0, 1, 2, ... the algorithm finds, on
//! every diagonal, the furthest point reachable with D edits, until one of them is the far corner;
//! then it walks back through the saved rounds to list the edits.

use algoviz::prelude::*;

/// One step of an edit script: "keep", "delete" or "insert", and the character.
struct Step {
    action: &'static str,
    c: u8,
}

/// Entry k + offset of v: the value for diagonal k.
fn at(v: &[i64], k: i64, offset: i64) -> i64 {
    v[(k + offset) as usize]
}

/// Explore until the corner is reached. Return, for every D tried, the furthest x on each diagonal
/// after that round: entry k + offset is diagonal k, where k = x - y.
fn shortest_edit(a: &[u8], b: &[u8], graph: &mut TracedGrid, furthest: &mut TracedGrid, t: &Tracer) -> Vec<Vec<i64>> {
    let n = a.len() as i64;
    let m = b.len() as i64;
    let offset = n + m + 1;
    let mut v = vec![0; (2 * offset + 1) as usize]; // v[k + offset]: the furthest x reached on diagonal k
    let mut history = Vec::new();
    for d in 0..=n + m {
        t.set("edits", d);
        let mut k = -d;
        while k <= d {
            // Reach diagonal k from a neighbour with one edit: down from k + 1 or right from k - 1,
            // whichever gets further.
            let mut x = if k == -d || (k != d && at(&v, k - 1, offset) < at(&v, k + 1, offset)) {
                at(&v, k + 1, offset) // down: insert b[y - 1]
            } else {
                at(&v, k - 1, offset) + 1 // right: delete a[x - 1]
            };
            let mut y = x - k;
            let inside = x <= n && y <= m; // the loop also visits points past the edges, which are not drawn
            if inside {
                graph.set(y, x, d);
            }
            while x < n && y < m && a[x as usize] == b[y as usize] {
                x += 1; // a snake: matching characters cost nothing
                y += 1;
                graph.set(y, x, d);
                graph.mark(y, x, "visited");
            }
            v[(k + offset) as usize] = x;
            if -m <= k && k <= n {
                furthest.set(0, k + m, x);
            }
            if x >= n && y >= m {
                history.push(v);
                return history;
            }
            k += 2;
        }
        history.push(v.clone());
    }
    history
}

/// Follow the saved rounds from the corner back to the start. Return the edit script in order.
fn walk_back(a: &[u8], b: &[u8], history: &[Vec<i64>], graph: &TracedGrid) -> Vec<Step> {
    let n = a.len() as i64;
    let m = b.len() as i64;
    let offset = n + m + 1;
    let mut script = Vec::new();
    let mut x = n;
    let mut y = m;
    for d in (1..history.len() as i64).rev() {
        let v = &history[(d - 1) as usize];
        let k = x - y;
        let previous_k = if k == -d || (k != d && at(v, k - 1, offset) < at(v, k + 1, offset)) { k + 1 } else { k - 1 };
        let previous_x = at(v, previous_k, offset);
        let previous_y = previous_x - previous_k;
        while x > previous_x && y > previous_y {
            graph.mark(y, x, "path");
            x -= 1;
            y -= 1;
            script.push(Step { action: "keep", c: a[x as usize] });
        }
        graph.mark(y, x, "path");
        if x == previous_x {
            script.push(Step { action: "insert", c: b[previous_y as usize] });
        } else {
            script.push(Step { action: "delete", c: a[previous_x as usize] });
        }
        x = previous_x;
        y = previous_y;
    }
    while x > 0 {
        // the snake of round 0 runs back to the start
        graph.mark(y, x, "path");
        x -= 1;
        y -= 1;
        script.push(Step { action: "keep", c: a[x as usize] });
    }
    graph.mark(0, 0, "path");
    script.reverse();
    script
}

/// One label per row or column: an empty one for the start, then each character.
fn labels(s: &str) -> Vec<String> {
    let mut out = vec![String::new()];
    out.extend(s.chars().map(|ch| ch.to_string()));
    out
}

/// The shortest edit script from a to b.
fn diff(a: &str, b: &str, t: &Tracer) -> Vec<Step> {
    let mut graph = t.table("edit graph", &labels(b), &labels(a));
    let diagonals: Vec<String> = (-(b.len() as i64)..=a.len() as i64).map(|k| k.to_string()).collect();
    let mut furthest = t.table("furthest x", &["x"], &diagonals);
    let mut out = t.text("diff", "");
    let history = shortest_edit(a.as_bytes(), b.as_bytes(), &mut graph, &mut furthest, t);
    let script = walk_back(a.as_bytes(), b.as_bytes(), &history, &graph);
    for step in &script {
        let at = out.size();
        let c = step.c as char;
        if step.action == "keep" {
            out.append(&format!(" {c}"));
        } else if step.action == "delete" {
            out.append(&format!("-{c}"));
            out.mark(at, "rejected");
            out.mark(at + 1, "rejected");
        } else {
            out.append(&format!("+{c}"));
            out.mark(at, "done");
            out.mark(at + 1, "done");
        }
    }
    script
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("visited", "Snake");
    t.legend("path", "Shortest edit path");
    t.legend("rejected", "Deleted");
    t.legend("done", "Inserted");
    diff(input["a"].as_str(), input["b"].as_str(), t);
}
