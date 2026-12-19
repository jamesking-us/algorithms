//! Voting rules for aggregating judges: several judges each rank the same candidate answers, and a
//! rule turns the rankings into one winner. Plurality counts first choices. The Borda count gives a
//! candidate m - 1 points for each first place, m - 2 for each second, and so on. Instant runoff removes
//! the candidate with the fewest first choices until one has a majority. The Condorcet winner beats every
//! other candidate head to head; there may be none, when the majorities run in a cycle. Ties go to the
//! candidate listed first.
//!
//! No language model runs here: the judges' rankings are given in the input.

use algoviz::prelude::*;

const PLURALITY: usize = 0; // columns of the scores table
const BORDA: usize = 1;
const RUNOFF: usize = 2;
const PAIRWISE: usize = 3;
const ORDINALS: [&str; 6] = ["1st", "2nd", "3rd", "4th", "5th", "6th"];

fn position(ranking: &[usize], c: usize) -> usize {
    ranking.iter().position(|&x| x == c).unwrap_or(ranking.len())
}

/// The candidate with the highest score among those given; ties go to the one listed first.
fn best(scores: &[i64], candidates: &[usize]) -> usize {
    let mut winner = candidates[0];
    for &c in candidates {
        if scores[c] > scores[winner] {
            winner = c;
        }
    }
    winner
}

fn ballot_labels(counts: &[i64]) -> Vec<String> {
    counts.iter().map(|&n| format!("{n}{}", if n > 1 { " judges" } else { " judge" })).collect()
}

fn score_columns(extra: &[String]) -> Vec<String> {
    let mut out: Vec<String> =
        ["plurality", "Borda", "runoff", "pairwise wins"].iter().map(|s| s.to_string()).collect();
    out.extend(extra.iter().cloned());
    out
}

/// The ballots table, filled in with every ballot's ranking.
fn ballot_table(names: &[String], counts: &[i64], rankings: &[Vec<usize>], t: &Tracer) -> TracedGrid {
    let mut ballots = t.table("ballots", &ballot_labels(counts), &ORDINALS[..names.len()]);
    for b in 0..rankings.len() {
        for place in 0..rankings[b].len() {
            ballots.set_text(b, place, &names[rankings[b][place]]);
        }
    }
    ballots
}

struct Election<'a> {
    t: Tracer,
    names: &'a [String],
    counts: &'a [i64],          // how many judges cast each kind of ballot
    rankings: &'a [Vec<usize>], // each ballot's candidates, best first
    judges: i64,
    ballots: TracedGrid,
    scores: TracedGrid,
    marked: Vec<(usize, usize)>, // ballot cells that carry a mark
    beaten: Vec<bool>,           // has some candidate beaten this one head to head?
}

impl<'a> Election<'a> {
    fn new(
        names: &'a [String],
        counts: &'a [i64],
        rankings: &'a [Vec<usize>],
        extra: &[String],
        t: &Tracer,
    ) -> Election<'a> {
        let ballots = ballot_table(names, counts, rankings, t);
        let scores = t.table("scores", names, &score_columns(extra));
        let mut judges = 0;
        for &n in counts {
            judges += n;
        }
        Election {
            t: t.clone(),
            names,
            counts,
            rankings,
            judges,
            ballots,
            scores,
            marked: Vec::new(),
            beaten: Vec::new(),
        }
    }

    fn plurality(&mut self, remaining: &[usize], column: usize) -> usize {
        let tally = self.first_choices(remaining, column);
        let winner = best(&tally, remaining);
        self.scores.mark(winner, column, "done");
        winner
    }

    fn borda(&mut self) -> usize {
        let m = self.names.len();
        let mut points = vec![0i64; m];
        for c in 0..m {
            self.scores.set(c, BORDA, 0);
        }
        for b in 0..self.rankings.len() {
            for place in 0..m - 1 {
                // the last place earns nothing
                let c = self.rankings[b][place];
                points[c] += self.counts[b] * (m - 1 - place) as i64;
                self.scores.set(c, BORDA, points[c]);
            }
        }
        let everyone: Vec<usize> = (0..m).collect();
        let winner = best(&points, &everyone);
        self.scores.mark(winner, BORDA, "done");
        winner
    }

    fn instant_runoff(&mut self) -> usize {
        let mut remaining: Vec<usize> = (0..self.names.len()).collect();
        let mut round_number = 1;
        loop {
            self.t.set("runoff round", round_number);
            let tally = self.first_choices(&remaining, RUNOFF);
            let leader = best(&tally, &remaining);
            let votes = tally[leader];
            if 2 * votes > self.judges || remaining.len() == 1 {
                self.scores.mark(leader, RUNOFF, "done");
                self.t.note(format!(
                    "Runoff round {round_number}: {} has {votes} of {} first choices, a majority",
                    self.names[leader], self.judges
                ));
                return leader;
            }
            let mut loser = remaining[0];
            for &c in &remaining {
                // the fewest first choices; a tie removes the one listed last
                if tally[c] <= tally[loser] {
                    loser = c;
                }
            }
            let at = remaining.iter().position(|&c| c == loser).unwrap();
            remaining.remove(at);
            self.scores.set_text(loser, RUNOFF, &format!("out {round_number}"));
            self.scores.mark(loser, RUNOFF, "rejected");
            for b in 0..self.rankings.len() {
                let place = position(&self.rankings[b], loser);
                self.mark_ballot(b, place, "rejected");
            }
            self.t.note(format!(
                "Runoff round {round_number}: no majority, so {}, with the fewest first choices ({}), is removed and \
                 its ballots go to their next choice",
                self.names[loser], tally[loser]
            ));
            round_number += 1;
        }
    }

    /// Fill in the head-to-head table and return the candidate who beats every other, or None.
    fn condorcet(&mut self, pairwise: &mut TracedGrid) -> Option<usize> {
        let m = self.names.len();
        let mut wins = vec![0i64; m];
        self.beaten = vec![false; m];
        for a in 0..m {
            for b in 0..m {
                if a == b {
                    pairwise.set_text(a, b, "-");
                    continue;
                }
                let mut prefer = 0;
                for k in 0..self.rankings.len() {
                    if position(&self.rankings[k], a) < position(&self.rankings[k], b) {
                        prefer += self.counts[k];
                    }
                }
                pairwise.set(a, b, prefer);
                if 2 * prefer > self.judges {
                    pairwise.mark(a, b, "done");
                    wins[a] += 1;
                    self.beaten[b] = true;
                }
            }
            self.scores.set(a, PAIRWISE, wins[a]);
        }
        for a in 0..m {
            if wins[a] == m as i64 - 1 {
                self.scores.mark(a, PAIRWISE, "done");
                return Some(a);
            }
        }
        None
    }

    fn clear_ballot_marks(&mut self) {
        for &(r, c) in &self.marked {
            self.ballots.mark(r, c, "idle");
        }
        self.marked.clear();
    }

    /// Count each ballot for its highest-ranked candidate still in the running.
    fn first_choices(&mut self, remaining: &[usize], column: usize) -> Vec<i64> {
        let mut tally = vec![0i64; self.names.len()];
        for &c in remaining {
            self.scores.set(c, column, 0);
        }
        for b in 0..self.rankings.len() {
            let mut place = 0;
            while !remaining.contains(&self.rankings[b][place]) {
                place += 1;
            }
            let top = self.rankings[b][place];
            self.mark_ballot(b, place, "frontier");
            tally[top] += self.counts[b];
            self.scores.set(top, column, tally[top]);
        }
        tally
    }

    fn mark_ballot(&mut self, b: usize, place: usize, state: &str) {
        self.ballots.mark(b, place, state);
        let cell = (b, place);
        if !self.marked.contains(&cell) {
            self.marked.push(cell);
        }
    }
}

/// Find the plurality, Borda, instant-runoff and Condorcet winners (None for none). With a spoiler, first
/// find the plurality winner as if that candidate had not stood.
fn elect(
    names: &[String],
    counts: &[i64],
    rankings: &[Vec<usize>],
    spoiler: Option<usize>,
    t: &Tracer,
) -> (usize, usize, usize, Option<usize>) {
    let mut extra = Vec::new();
    if let Some(s) = spoiler {
        extra.push(format!("plurality without {}", names[s]));
    }
    let mut election = Election::new(names, counts, rankings, &extra, t);
    let everyone: Vec<usize> = (0..names.len()).collect();
    let mut before = None;
    if let Some(s) = spoiler {
        let mut without = Vec::new();
        for &c in &everyone {
            if c != s {
                without.push(c);
            }
        }
        let b = election.plurality(&without, PAIRWISE + 1);
        before = Some(b);
        t.set("plurality winner", names[b].as_str());
        t.note(format!("Without {}, plurality elects {}", names[s], names[b]));
        election.clear_ballot_marks();
    }
    let plurality = election.plurality(&everyone, PLURALITY);
    t.set("plurality winner", names[plurality].as_str());
    if let Some(s) = spoiler
        && Some(plurality) != before
    {
        t.note(format!(
            "With {} standing, plurality elects {}: a candidate who cannot win has changed the winner by splitting \
             first choices",
            names[s], names[plurality]
        ));
    }
    election.clear_ballot_marks();
    let borda = election.borda();
    t.set("Borda winner", names[borda].as_str());
    let runoff = election.instant_runoff();
    t.set("runoff winner", names[runoff].as_str());
    election.clear_ballot_marks();
    let mut pairwise = t.table("head to head", names, names);
    let condorcet = election.condorcet(&mut pairwise);
    let summary = format!(
        "Plurality elects {}, the Borda count {}, instant runoff {}",
        names[plurality], names[borda], names[runoff]
    );
    if let Some(c) = condorcet {
        t.set("Condorcet winner", names[c].as_str());
        t.note(format!("{summary}; {} beats every other candidate head to head", names[c]));
    } else if election.beaten.iter().all(|&b| b) {
        t.set("Condorcet winner", "none");
        t.note(format!(
            "{summary}. Every candidate loses to some other head to head: the majorities form a cycle and there is \
             no Condorcet winner"
        ));
    } else {
        t.set("Condorcet winner", "none");
        t.note(format!(
            "{summary}. No candidate beats every other head to head, since some pairs tie, so there is no Condorcet \
             winner"
        ));
    }
    (plurality, borda, runoff, condorcet)
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Counted");
    t.legend("done", "Wins");
    t.legend("rejected", "Eliminated");
    let names = input["candidates"].as_string_vec();
    let index_of = |name: &str| names.iter().position(|n| n == name).unwrap_or(names.len());
    let mut counts = Vec::new();
    let mut rankings = Vec::new();
    for ballot in input["ballots"].as_array() {
        counts.push(ballot["count"].as_i64());
        let mut ranking = Vec::new();
        for ch in ballot["ranking"].as_str().chars() {
            ranking.push(index_of(&ch.to_string()));
        }
        rankings.push(ranking);
    }
    let spoiler = if input.contains("spoiler") { Some(index_of(input["spoiler"].as_str())) } else { None };
    elect(&names, &counts, &rankings, spoiler, t);
}
