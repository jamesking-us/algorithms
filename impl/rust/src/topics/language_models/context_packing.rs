//! Packing a context window: each retrieved chunk costs tokens and has a relevance score, and the
//! prompt has a token budget. Three ways to choose: take chunks by score, take them by score per token,
//! or find the best set exactly with the 0/1 knapsack recurrence. The first two are quick and can be
//! wrong; the third is always right and costs a table.
//!
//! The chunks, their token counts and their scores are made up: no retriever or model runs here.

use algoviz::prelude::*;

// The columns of the chunks table.
const TOKENS: usize = 0;
const SCORE: usize = 1;
const PER100: usize = 2;
const BY_SCORE: usize = 3;
const BY_DENSITY: usize = 4;
const OPTIMAL: usize = 5;
// The columns of the results table.
const USED: usize = 0;
const TOTAL: usize = 1;

struct Chunk {
    tokens: i64,
    score: i64,
}

/// Is chunk a strictly better than chunk b? Densities are compared by cross-multiplying, with no division.
fn better(a: &Chunk, b: &Chunk, by_density: bool) -> bool {
    if by_density {
        return a.score * b.tokens > b.score * a.tokens;
    }
    a.score > b.score
}

/// The chunks from best to worst: by score, or by score per token. Equal ones stay in input order.
fn ranked(chunks: &[Chunk], by_density: bool) -> Vec<usize> {
    let mut order: Vec<usize> = Vec::new();
    for i in 0..chunks.len() {
        let mut at = order.len();
        while at > 0 && better(&chunks[i], &chunks[order[at - 1]], by_density) {
            at -= 1;
        }
        order.insert(at, i);
    }
    order
}

/// Go down the ranking and take every chunk that still fits.
fn greedy(
    chunks: &[Chunk],
    budget: i64,
    by_density: bool,
    column: usize,
    table: &mut TracedGrid,
    t: &Tracer,
) -> Vec<usize> {
    let mut chosen = Vec::new();
    let mut left = budget;
    for i in ranked(chunks, by_density) {
        t.set("budget left", left);
        if table.get(i, TOKENS) <= left {
            left -= chunks[i].tokens;
            chosen.push(i);
            table.set_text(i, column, "in");
            table.mark(i, column, "done");
        } else {
            table.set_text(i, column, "out");
            table.mark(i, column, "rejected");
        }
    }
    t.set("budget left", left);
    chosen
}

/// The largest number of tokens that divides every cost and the budget: the table needs one column per unit.
fn unit_of(chunks: &[Chunk], budget: i64) -> i64 {
    let mut unit = budget;
    for chunk in chunks {
        let mut a = unit;
        let mut b = chunk.tokens;
        while b != 0 {
            let rest = a % b;
            a = b;
            b = rest;
        }
        unit = a;
    }
    unit
}

/// The best set exactly. best[c] is the highest score reachable with c units of budget and the
/// chunks seen so far; a chunk either leaves best[c] alone or improves it to best[c - cost] + score.
fn optimal(chunks: &[Chunk], budget: i64, unit: i64, best: &mut TracedArray, table: &mut TracedGrid) -> Vec<usize> {
    let capacity = budget / unit;
    let n = chunks.len();
    let mut took = vec![vec![false; (capacity + 1) as usize]; n];
    for (i, chunk) in chunks.iter().enumerate() {
        let cost = chunk.tokens / unit;
        table.mark(i, TOKENS, "active");
        for c in (cost..=capacity).rev() {
            // downwards, so that a chunk is not used twice
            let with_chunk = best.peek(c - cost) + chunk.score;
            if with_chunk > best.peek(c) {
                best.set(c, with_chunk);
                took[i][c as usize] = true;
            }
        }
        table.mark(i, TOKENS, "idle");
    }

    // Walk back from the full budget to read off which chunks the best score used.
    let mut chosen = Vec::new();
    let mut c = capacity;
    for i in (0..n).rev() {
        if took[i][c as usize] {
            chosen.push(i);
            c -= chunks[i].tokens / unit;
            table.set_text(i, OPTIMAL, "in");
            table.mark(i, OPTIMAL, "done");
        } else {
            table.set_text(i, OPTIMAL, "out");
            table.mark(i, OPTIMAL, "rejected");
        }
    }
    chosen.reverse();
    chosen
}

/// Write a policy's tokens used and total score into the results table. Returns the score.
fn report(results: &mut TracedGrid, row: usize, chunks: &[Chunk], chosen: &[usize]) -> i64 {
    let mut used = 0;
    let mut score = 0;
    for &i in chosen {
        used += chunks[i].tokens;
        score += chunks[i].score;
    }
    results.set(row, USED, used);
    results.set(row, TOTAL, score);
    score
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "In the prompt");
    t.legend("rejected", "Left out");
    t.legend("target", "The best score possible");
    t.legend("frontier", "Below the best");
    let mut names = Vec::new();
    let mut chunks = Vec::new();
    for chunk in input["chunks"].as_array() {
        names.push(chunk[0].as_str().to_string());
        chunks.push(Chunk { tokens: chunk[1].as_i64(), score: chunk[2].as_i64() });
    }
    let budget = input["budget"].as_i64();
    let mut table = t.table("chunks", &names, &["tokens", "score", "per 100", "by score", "by density", "optimal"]);
    for (i, chunk) in chunks.iter().enumerate() {
        table.set(i, TOKENS, chunk.tokens);
        table.set(i, SCORE, chunk.score);
        table.set(i, PER100, chunk.score * 100 / chunk.tokens);
    }
    let mut results =
        t.table("results", &["greedy by score", "greedy by density", "optimal"], &["tokens used", "score"]);
    t.set("budget", budget);

    let chosen = greedy(&chunks, budget, false, BY_SCORE, &mut table, t);
    let by_score = report(&mut results, 0, &chunks, &chosen);
    let chosen = greedy(&chunks, budget, true, BY_DENSITY, &mut table, t);
    let by_density = report(&mut results, 1, &chunks, &chosen);
    t.set("budget left", Json::Null);

    let unit = unit_of(&chunks, budget);
    let mut best = t.array("best score by budget", vec![0; (budget / unit + 1) as usize]);
    t.note(format!("The exact answer: one bar per {unit} tokens of budget, raised chunk by chunk"));
    let chosen = optimal(&chunks, budget, unit, &mut best, &mut table);
    let best_score = report(&mut results, 2, &chunks, &chosen);

    results.mark(0, TOTAL, if by_score == best_score { "target" } else { "frontier" });
    results.mark(1, TOTAL, if by_density == best_score { "target" } else { "frontier" });
    results.mark(2, TOTAL, "target");
    let mut missed = Vec::new();
    if by_score < best_score {
        missed.push("by score");
    }
    if by_density < best_score {
        missed.push("by density");
    }
    if missed.is_empty() {
        t.note(format!("Both greedy rules find the best score, {best_score}"));
    } else {
        let mut who = missed[0].to_string();
        for m in &missed[1..] {
            who += &format!(" and greedy {m}");
        }
        t.note(format!("The best score is {best_score}. Greedy {who} missed it"));
    }
}
