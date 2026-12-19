//! Repo map: choose which files of a repository to outline for the model. Files are nodes and an
//! edge runs from a file to each file it refers to. Rank the files by personalised PageRank, a walk
//! along the references that keeps restarting at the files in the conversation, then take outlines in
//! rank order until the token budget is full.
//!
//! No language model runs here. The graph and the outlines are scripted, and a token is a word.

use algoviz::prelude::*;

const DAMPING: f64 = 0.85; // the share of a file's rank that follows its references; the rest restarts
const TOLERANCE: f64 = 0.0001; // stop when a round changes the ranks by less than this in total
const MAX_ROUNDS: i64 = 100;
const SHOWN_ROUNDS: i64 = 2; // rounds recorded in full before the trace skips ahead
const CHAT_WEIGHT: f64 = 50.0; // extra restart weight for a file in the conversation; every file has 1 to begin with

struct Conversation {
    name: String,
    files: Vec<usize>,
}

/// Tokens of an outline, counting a token as a word.
fn count_words(text: &str) -> i64 {
    let mut words = 0;
    let mut inside = false;
    for ch in text.bytes() {
        if ch == b' ' {
            inside = false;
        } else if !inside {
            inside = true;
            words += 1;
        }
    }
    words
}

/// Where the walk restarts: mostly at the conversation's files, evenly everywhere without any.
fn restart_weights(n: usize, conversation: &[usize]) -> Vec<f64> {
    let mut weight = vec![1.0; n];
    for &f in conversation {
        weight[f] += CHAT_WEIGHT;
    }
    let mut total = 0.0;
    for &w in &weight {
        total += w;
    }
    for w in weight.iter_mut() {
        *w /= total;
    }
    weight
}

/// Rank every file. The ranks are positive and add up to 1.
fn personalised_pagerank(g: &TracedGraph, restart: &[f64], t: &Tracer) -> Vec<f64> {
    let n = g.size();
    let mut links: Vec<Vec<usize>> = vec![Vec::new(); n]; // the files each file refers to
    for edge in g.edges() {
        links[edge.u].push(edge.v);
    }
    let mut rank = restart.to_vec();
    for (u, &r) in rank.iter().enumerate() {
        g.set_value(u, r);
    }
    let mut rounds = 0;
    let mut change = 1.0;
    while change >= TOLERANCE && rounds < MAX_ROUNDS {
        rounds += 1;
        if rounds == SHOWN_ROUNDS + 1 {
            t.note(
                "Each round moves less than the one before. The trace skips ahead to the round where the ranks settle",
            );
            t.pause();
        }
        let mut stranded = 0.0; // rank held by files that refer to nothing
        for u in 0..links.len() {
            if links[u].is_empty() {
                stranded += rank[u];
            }
        }
        let mut new_rank = vec![0.0; n];
        for v in 0..n {
            new_rank[v] = (1.0 - DAMPING) * restart[v] + DAMPING * stranded * restart[v];
        }
        for u in 0..links.len() {
            if !links[u].is_empty() {
                let gift = DAMPING * rank[u] / links[u].len() as f64;
                for &v in &links[u] {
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
    }
    t.resume();
    if rounds > SHOWN_ROUNDS {
        for (u, &r) in rank.iter().enumerate() {
            g.set_value(u, r);
        }
    }
    rank
}

/// The files from highest rank to lowest, earlier file first among equals.
fn by_rank(rank: &[f64]) -> Vec<usize> {
    let mut order: Vec<usize> = Vec::new();
    for f in 0..rank.len() {
        let mut at = order.len();
        while at > 0 && rank[order[at - 1]] < rank[f] {
            at -= 1;
        }
        order.insert(at, f);
    }
    order
}

/// For each conversation in turn, the files whose outlines go in the map, best first.
fn build_maps(
    g: &TracedGraph,
    outlines: &[String],
    budget: i64,
    conversations: &[Conversation],
    t: &Tracer,
) -> Vec<Vec<usize>> {
    let n = g.size();
    let mut tokens = Vec::new();
    for outline in outlines {
        tokens.push(count_words(outline));
    }
    let mut labels = Vec::new();
    for f in 0..n {
        labels.push(g.label(f).to_string());
    }
    let mut names = Vec::new();
    for conversation in conversations {
        names.push(conversation.name.clone());
    }
    let mut ranks = t.table("rank in thousandths", &labels, &names);
    let mut repo_map = t.table("repo map", NO_LABELS, &["conversation", "tokens", "total"]);
    t.set("token budget", budget);
    let mut maps = Vec::new();
    for (c, conversation) in conversations.iter().enumerate() {
        let files = &conversation.files;
        if c > 0 {
            for f in 0..n {
                g.mark_node(f, "idle");
            }
        }
        t.set("conversation", conversation.name.as_str());
        for &f in files {
            g.mark_node(f, "target");
            ranks.mark(f, c, "target");
        }
        let rank = personalised_pagerank(g, &restart_weights(n, files), t);
        for (f, &r) in rank.iter().enumerate() {
            ranks.set(f, c, (r * 1000.0 + 0.5) as i64);
        }

        // Take outlines in rank order until the next one does not fit.
        let mut chosen = Vec::new();
        let mut used = 0;
        for f in by_rank(&rank) {
            if files.contains(&f) {
                continue; // the model already has the whole file
            }
            let cost = tokens[f];
            if used + cost > budget {
                g.mark_node(f, "rejected");
                ranks.mark(f, c, "rejected");
                t.note(format!(
                    "{} is next by rank, but its {} tokens would take the map past the budget of {}: the map is full at {}",
                    g.label(f),
                    cost,
                    budget,
                    used
                ));
                break;
            }
            used += cost;
            chosen.push(f);
            g.mark_node(f, "done");
            ranks.mark(f, c, "done");
            let row = repo_map.add_labelled_row(&outlines[f]);
            repo_map.set(row, 0, c + 1);
            repo_map.set(row, 1, cost);
            repo_map.set(row, 2, used);
        }
        t.set("map tokens", used);
        maps.push(chosen);
    }
    maps
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("target", "In the conversation");
    t.legend("done", "In the map");
    t.legend("rejected", "Does not fit");
    let g = t.graph("repo", &input["graph"]);
    let outlines = input["outlines"].as_string_vec();
    let mut conversations = Vec::new();
    for item in input["conversations"].as_array() {
        conversations.push(Conversation {
            name: item["name"].as_str().to_string(),
            files: item["files"].as_i64_vec().iter().map(|&f| f as usize).collect(),
        });
    }
    build_maps(&g, &outlines, input["budget"].as_i64(), &conversations, t);
}
