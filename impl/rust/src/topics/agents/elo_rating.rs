//! Elo ratings from pairwise comparisons: every model starts with the same rating. Before a comparison
//! the ratings give an expected score for each side, from a logistic curve of the rating difference; after
//! it, each rating moves by K times (actual score minus expected score). A surprising win moves the ratings
//! a lot, an expected one hardly at all.

use algoviz::prelude::*;
use std::f64::consts::LN_10;

const START: f64 = 1500.0; // everyone's first rating
const RATING: usize = 0; // the columns of the table
const WINS: usize = 1;
const LOSSES: usize = 2;

/// The chance the ratings give to the first side: 1 / (1 + 10^((opponent - rating) / 400)).
fn expected_score(rating: f64, opponent: f64) -> f64 {
    1.0 / (1.0 + fmath::exp((opponent - rating) / 400.0 * LN_10))
}

/// A stand-in for a judge comparing two answers: pick two models at random and let the first win
/// with the chance its hidden strength gives it. Return (winner, loser) pairs.
fn drawn_games(strengths: &[i64], count: i64, prng: &mut Prng) -> Vec<(usize, usize)> {
    let models = strengths.len();
    let mut games = Vec::new();
    for _ in 0..count {
        let first = prng.next_int(models);
        let mut second = prng.next_int(models - 1);
        if second >= first {
            second += 1;
        }
        let chance = expected_score(strengths[first] as f64, strengths[second] as f64);
        if prng.next_double() < chance {
            games.push((first, second));
        } else {
            games.push((second, first));
        }
    }
    games
}

/// Update the ratings after each (winner, loser) game in turn and return the final ratings.
fn rate(
    names: &[String],
    games: &[(usize, usize)],
    k: f64,
    table: &mut TracedGrid,
    chart: &TracedPlot,
    t: &Tracer,
) -> Vec<f64> {
    let models = names.len();
    let mut ratings = vec![START; models];
    for model in 0..models {
        table.set_real(model, RATING, START);
        table.set(model, WINS, 0);
        table.set(model, LOSSES, 0);
        chart.add(&names[model], 0, START);
    }
    let mut biggest = 0.0; // the largest single change so far
    for (game, &(winner, loser)) in games.iter().enumerate() {
        let winner_name = &names[winner];
        let loser_name = &names[loser];
        t.set("game", format!("{}: {winner_name} beats {loser_name}", game + 1));
        let winner_rating = table.get_real(winner, RATING);
        let loser_rating = table.get_real(loser, RATING);
        let expected = expected_score(winner_rating, loser_rating);
        let change = k * (1.0 - expected); // the loser's change is k * (0 - (1 - expected)): the same size
        if expected < 0.4 && change > biggest {
            biggest = change;
            t.note(format!(
                "Upset: the ratings gave {winner_name} a {}% chance against {loser_name}, so {} points change hands",
                (expected * 100.0 + 0.5) as i64,
                (change + 0.5) as i64
            ));
        }
        ratings[winner] = winner_rating + change;
        ratings[loser] = loser_rating - change;
        table.set_real(winner, RATING, ratings[winner]);
        table.set(winner, WINS, table.value(winner, WINS) + 1);
        table.set_real(loser, RATING, ratings[loser]);
        table.set(loser, LOSSES, table.value(loser, LOSSES) + 1);
        chart.add(winner_name, game + 1, ratings[winner]);
        chart.add(loser_name, game + 1, ratings[loser]);
    }
    for model in 0..models {
        // Carry every line to the right edge.
        chart.add(&names[model], games.len() as f64, ratings[model]);
    }
    ratings
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Leader");
    let names = input["models"].as_string_vec();
    let games: Vec<(usize, usize)> = if input.contains("games") {
        input["games"].as_array().iter().map(|game| (game[0].as_usize(), game[1].as_usize())).collect()
    } else {
        let mut prng = Prng::new(input["seed"].as_u64());
        drawn_games(&input["strengths"].as_i64_vec(), input["rounds"].as_i64(), &mut prng)
    };
    let mut table = t.table("ratings", &names, &["rating", "wins", "losses"]);
    let chart = t.plot("rating after each game", &names, "game", "rating");
    let k = input["k"].as_i64();
    t.set("K", k);
    let ratings = rate(&names, &games, k as f64, &mut table, &chart, t);
    let mut best = 0;
    for model in 1..names.len() {
        if ratings[model] > ratings[best] {
            best = model;
        }
    }
    table.mark(best, RATING, "done");
    t.note(format!(
        "After {} games {} leads with a rating of {}",
        games.len(),
        names[best],
        (ratings[best] + 0.5) as i64
    ));
}
