//! Naive Bayes: classify by counting how often each feature value occurs with each class, then multiplying.

use algoviz::prelude::*;

/// Where the counts live. Row 0 of the table counts the examples of each class;
/// feature f's value v has the row `first_row[f] + v`, counting the examples of each class that had it.
struct Layout {
    first_row: Vec<usize>,
    choices: Vec<i64>, // how many different values each feature can take
    smoothing: i64,    // added to every count, so that nothing unseen is impossible
}

/// Training is only counting: add one example to the table.
fn learn(counts: &mut TracedGrid, layout: &Layout, example: &[usize], label: usize) {
    counts.set(0, label, counts.value(0, label) + 1);
    for f in 0..example.len() {
        let row = layout.first_row[f] + example[f];
        counts.set(row, label, counts.value(row, label) + 1);
    }
}

/// log P(class) plus log P(value | class) for each of the query's values. Nothing if one of them is zero.
///
/// Adding logarithms is multiplying probabilities, without the product shrinking until it underflows.
fn log_score(counts: &TracedGrid, t: &Tracer, layout: &Layout, query: &[usize], c: usize, name: &str) -> Option<f64> {
    let mut examples = 0;
    for k in 0..counts.cols() {
        examples += counts.value(0, k);
    }
    let in_class = counts.get(0, c);
    if in_class == 0 {
        return None;
    }
    let mut score = fmath::log(in_class as f64 / examples as f64); // the prior: how common the class is
    t.set(name, score);
    for f in 0..query.len() {
        let seen = counts.get(layout.first_row[f] + query[f], c);
        if seen + layout.smoothing == 0 {
            return None;
        }
        let likelihood = (seen + layout.smoothing) as f64 / (in_class + layout.smoothing * layout.choices[f]) as f64;
        t.set("likelihood", likelihood);
        score += fmath::log(likelihood);
        t.set(name, score);
    }
    Some(score)
}

/// Turn log scores into probabilities that add up to 1. All zero if every class was ruled out.
fn probabilities(scores: &[Option<f64>]) -> Vec<f64> {
    let mut top: Option<f64> = None;
    for &score in scores {
        if let Some(score) = score
            && top.is_none_or(|top| score > top)
        {
            top = Some(score);
        }
    }
    // Subtracting the largest score first keeps exp away from underflow; the ratios do not change.
    let mut weights = Vec::new();
    let mut total = 0.0;
    for &score in scores {
        let weight = match score {
            Some(score) => fmath::exp(score - top.unwrap()),
            None => 0.0,
        };
        weights.push(weight);
        total += weight;
    }
    for weight in weights.iter_mut() {
        *weight = if total > 0.0 { *weight / total } else { 0.0 };
    }
    weights
}

/// The class with the highest score, the earlier of two equal ones, or None if every class is ruled out.
fn classify(counts: &TracedGrid, t: &Tracer, layout: &Layout, query: &[usize], classes: &[String]) -> Option<usize> {
    let mut scores: Vec<Option<f64>> = Vec::new();
    let mut best: Option<usize> = None;
    for (c, class) in classes.iter().enumerate() {
        let name = format!("log score for {class}");
        let score = log_score(counts, t, layout, query, c, &name);
        match score {
            None => t.set(&name, "ruled out by a zero"),
            Some(value) => {
                if best.is_none_or(|b| value > scores[b].unwrap()) {
                    best = Some(c);
                }
            }
        }
        scores.push(score);
    }
    let shares = probabilities(&scores);
    for (c, class) in classes.iter().enumerate() {
        t.set(format!("P({class})"), shares[c]);
    }
    best
}

/// The position of a word in a list of words.
fn index_of(words: &[String], word: &str) -> usize {
    words.iter().position(|w| w == word).unwrap()
}

fn joined(words: &[String], count: usize) -> String {
    words[..count].join(", ")
}

pub fn run(input: &Json, t: &Tracer) {
    let classes = input["classes"].as_string_vec();
    let mut values: Vec<Vec<String>> = Vec::new();
    let mut row_labels = vec!["all".to_string()];
    let mut layout = Layout { first_row: Vec::new(), choices: Vec::new(), smoothing: input["smoothing"].as_i64() };
    for feature in input["features"].as_array() {
        let words = feature["values"].as_string_vec();
        layout.first_row.push(row_labels.len());
        layout.choices.push(words.len() as i64);
        row_labels.extend(words.iter().cloned());
        values.push(words);
    }
    let mut counts = t.table("counts", &row_labels, &classes);
    t.set("smoothing", layout.smoothing);

    t.note("Count the examples: how often does each value occur with each class?");
    let mut number = 0;
    for item in input["examples"].as_array() {
        let words = item.as_string_vec();
        let example: Vec<usize> = (0..values.len()).map(|f| index_of(&values[f], &words[f])).collect();
        let label = index_of(&classes, &words[values.len()]);
        number += 1;
        t.note(format!("Example {} ({}): {}", number, classes[label], joined(&words, values.len())));
        learn(&mut counts, &layout, &example, label);
    }
    // Write down the combinations that never occurred: the zeros are what smoothing is for.
    for row in 0..counts.rows() {
        for c in 0..counts.cols() {
            if counts.value(row, c) == 0 {
                counts.set(row, c, 0);
            }
        }
    }

    let mut answered: Option<usize> = None;
    for item in input["queries"].as_array() {
        let words = item.as_string_vec();
        let query: Vec<usize> = (0..values.len()).map(|f| index_of(&values[f], &words[f])).collect();
        if let Some(previous) = answered {
            counts.mark(0, previous, "idle");
        }
        t.note(format!("Classify: {}", joined(&words, words.len())));
        answered = classify(&counts, t, &layout, &query, &classes);
        t.set("answer", answered.map_or("none", |a| classes[a].as_str()));
        if let Some(answer) = answered {
            counts.mark(0, answer, "done");
        }
    }
}
