//! Reciprocal rank fusion: merge a keyword ranking and a semantic ranking of the same documents.
//! Every list that returned a document gives it 1 / (k + its rank there); the sums decide the final order.
//! Only ranks are used, so the two searches' scores need not be on the same scale.

use algoviz::prelude::*;

const SOURCES: [&str; 2] = ["keyword", "semantic"];
const SCORE: [usize; 2] = [0, 2]; // the column of each search's own score
const RANK: [usize; 2] = [1, 3]; // the column of the document's rank in each search
const FUSED: usize = 4;
const FINAL: usize = 5;
const SHOWN: f64 = 1000.0; // the table shows fused scores times 1000: a cell has room for three digits

/// The documents with a positive score, best first. Equal scores keep their original order.
fn ranking(scores: &[f64]) -> Vec<usize> {
    let mut order: Vec<usize> = Vec::new();
    for d in 0..scores.len() {
        if scores[d] > 0.0 {
            let mut place = order.len();
            while place > 0 && scores[d] > scores[order[place - 1]] {
                place -= 1;
            }
            order.insert(place, d);
        }
    }
    order
}

/// Each document's fused score: the sum of 1 / (k + rank) over the lists it appears in.
fn fuse(table: &mut TracedGrid, rankings: &[Vec<usize>], k: f64, documents: usize) -> Vec<f64> {
    let mut fused = vec![0.0; documents];
    for (source, ranked) in rankings.iter().enumerate() {
        for (position, &d) in ranked.iter().enumerate() {
            let rank = position + 1;
            table.set(d, RANK[source], rank);
            fused[d] += 1.0 / (k + rank as f64);
            table.set_real(d, FUSED, SHOWN * fused[d]);
        }
    }
    fused
}

fn place_name(rank: i64) -> String {
    if rank == 0 { "not returned".to_string() } else { format!("rank {rank}") }
}

pub fn run(input: &Json, t: &Tracer) {
    let names = input["documents"].as_string_vec();
    let count = names.len();
    let sources = SOURCES.len();
    let k = input["k"].as_i64();
    let mut table = t.table(
        "fusion",
        &names,
        &["keyword score", "keyword rank", "semantic score", "semantic rank", "fused x 1000", "final rank"],
    );
    t.legend("path", "Winner");
    t.set("k", k);

    // What each search reports. A score of 0 means that search did not return the document.
    let mut scores: Vec<Vec<f64>> = Vec::new();
    for source in SOURCES {
        scores.push(input[source].as_f64_vec());
    }
    for source in 0..sources {
        for d in 0..count {
            if scores[source][d] > 0.0 {
                table.set_real(d, SCORE[source], scores[source][d]);
            } else {
                table.set_text(d, SCORE[source], "-");
            }
        }
    }

    let mut rankings = Vec::new();
    for source in &scores {
        rankings.push(ranking(source));
    }
    let fused = fuse(&mut table, &rankings, k as f64, count);
    let final_order = ranking(&fused);
    for (position, &d) in final_order.iter().enumerate() {
        table.set(d, FINAL, position + 1);
    }
    if !final_order.is_empty() {
        let winner = final_order[0];
        table.mark(winner, FUSED, "path");
        table.mark(winner, FINAL, "path");
        t.note(format!(
            "{} wins: keyword {}, semantic {}",
            names[winner],
            place_name(table.value(winner, RANK[0])),
            place_name(table.value(winner, RANK[1]))
        ));
    }
}
