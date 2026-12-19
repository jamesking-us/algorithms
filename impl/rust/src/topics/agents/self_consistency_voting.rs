//! Parallelization, two ways. Voting: ask the same question several times and keep the most common
//! answer, which helps exactly when the right answer is more likely than any single wrong one. Sectioning:
//! split a job into independent parts, give each to its own worker, and join the results. The model is a
//! stand-in: a noisy answerer that is right with a fixed probability, drawn from the shared generator.

use algoviz::prelude::*;

/// The stand-in for one model call: the right answer `truth` p times in 100, otherwise one of the other
/// answers, chosen in proportion to weights (one weight per wrong answer, in order).
fn noisy_answer(prng: &mut Prng, truth: usize, p: i64, weights: &[i64]) -> usize {
    if prng.next_int(100i64) < p {
        return truth;
    }
    let mut total = 0;
    for &weight in weights {
        total += weight;
    }
    let mut pick = prng.next_int(total);
    let mut k = 0;
    while pick >= weights[k] {
        pick -= weights[k];
        k += 1;
    }
    if k < truth { k } else { k + 1 } // the k-th answer that is not the right one
}

/// The answer given most often. Among equals, the one that was given first.
fn plurality(answers: &[usize], options: usize) -> Option<usize> {
    let mut count = vec![0; options];
    for &answer in answers {
        count[answer] += 1;
    }
    let mut best = 0;
    for &c in &count {
        best = best.max(c);
    }
    answers.iter().copied().find(|&answer| count[answer] == best) // none if there are no answers at all
}

/// Ask the question n times, tally the answers as they arrive, and return the winner.
fn vote(
    tally: &mut TracedArray,
    samples: &mut TracedList<usize>,
    prng: &mut Prng,
    n: i64,
    truth: usize,
    p: i64,
    weights: &[i64],
) -> usize {
    tally.mark(truth, "target");
    let mut answers = Vec::new();
    for _ in 0..n {
        let answer = noisy_answer(prng, truth, p, weights);
        answers.push(answer);
        samples.append(answer);
        tally.set(answer, tally.peek(answer) + 1);
    }
    let winner = plurality(&answers, tally.size()).expect("no answers at all");
    tally.mark(winner, if winner == truth { "done" } else { "rejected" });
    winner
}

/// How many of `trials` separate votes of n answers each come out right.
fn measure(prng: &mut Prng, n: usize, trials: i64, options: usize, truth: usize, p: i64, weights: &[i64]) -> i64 {
    let mut right = 0;
    let mut answers = vec![0; n];
    for _ in 0..trials {
        for answer in answers.iter_mut() {
            *answer = noisy_answer(prng, truth, p, weights);
        }
        if plurality(&answers, options) == Some(truth) {
            right += 1;
        }
    }
    right
}

/// What every vote asks: how many answers there are, which is right, and how the wrong ones are weighted.
struct Question<'a> {
    options: usize,
    truth: usize,
    weights: &'a [i64],
}

/// Measure the vote's accuracy for every p in `ps` and every number of votes in `sizes`, and chart it in
/// percent. Return the counts of right outcomes, by p and then by size.
fn accuracy_chart(
    chart: &TracedPlot,
    prng: &mut Prng,
    sizes: &[i64],
    trials: i64,
    question: &Question,
    ps: &[i64],
) -> Vec<Vec<i64>> {
    let mut counts = Vec::new();
    for &p in ps {
        let mut row = Vec::new();
        for &n in sizes {
            let right = measure(prng, n as usize, trials, question.options, question.truth, p, question.weights);
            chart.add(&format!("p = {p}%"), n, 100.0 * right as f64 / trials as f64);
            row.push(right);
        }
        counts.push(row);
    }
    counts
}

/// Sectioning: cut the job into as many runs of neighbouring items as there are result slots, let one
/// worker total each run, and join the totals. A worker's time is the size of its part. Return the joined
/// total and the time taken when the workers run side by side.
fn section(job: &TracedArray, results: &mut TracedArray, t: &Tracer) -> (i64, i64) {
    let n = job.size() as i64;
    let workers = results.size() as i64;
    let mut longest = 0;
    for w in 0..workers {
        let lo = w * n / workers;
        let hi = (w + 1) * n / workers - 1;
        job.range("part", lo, hi);
        let mut subtotal = 0;
        for i in lo..=hi {
            subtotal += job.get(i);
        }
        results.set(w, subtotal);
        longest = longest.max(subtotal);
    }
    job.range("part", 0, -1);
    let mut total = 0;
    for w in 0..workers {
        total += results.get(w); // the join
    }
    t.set("joined result", total);
    t.set("time in parallel", longest);
    (total, longest)
}

pub fn run(input: &Json, t: &Tracer) {
    if input.contains("items") {
        let workers = input["workers"].as_usize();
        let job = t.array("job", input["items"].as_i64_vec());
        let mut results = t.array("results", vec![0; workers]);
        let joined = section(&job, &mut results, t);
        t.note(format!(
            "One worker doing every part in turn would take {} units of time; {workers} side by side take as long as \
             the largest part, {}",
            joined.0, joined.1
        ));
        return;
    }
    t.legend("target", "Right answer");
    t.legend("done", "Winner, right");
    t.legend("rejected", "Winner, wrong");
    let mut prng = Prng::new(input["seed"].as_u64());
    let options = input["options"].as_usize();
    let truth = input["truth"].as_usize();
    let samples_wanted = input["samples"].as_i64();
    let trials = input["trials"].as_i64();
    let ps = input["p"].as_i64_vec();
    let weights = input["weights"].as_i64_vec();
    let mut tally = t.array("tally", vec![0; options]);
    let mut samples = t.list("answers");
    let winner = vote(&mut tally, &mut samples, &mut prng, samples_wanted, truth, ps[0], &weights);
    t.note(format!(
        "Answer {truth} is the right one, and {} of the {samples_wanted} answers gave it: the vote picks answer \
         {winner}, which is {}",
        tally.peek(truth),
        if winner == truth { "right" } else { "wrong" }
    ));
    let series: Vec<String> = ps.iter().map(|p| format!("p = {p}%")).collect();
    let chart = t.plot("accuracy", &series, "answers per vote", "votes that are right, %");
    t.note(format!(
        "Now measure: for each size of vote, {trials} separate votes, for each chance p of a single right answer"
    ));
    let question = Question { options, truth, weights: &weights };
    accuracy_chart(&chart, &mut prng, &input["sizes"].as_i64_vec(), trials, &question, &ps);
}
