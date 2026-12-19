//! Sampling the next token: temperature reshapes the probabilities, top-k and top-p cut off the unlikely tail, and a random draw picks one.

use algoviz::prelude::*;

/// The colours of the outlines drawn for the temperatures being compared.
const COLOURS: [&str; 4] = ["tree", "pivot", "target", "visited"];

type Outline = Vec<(f64, f64)>;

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

/// Scale what is left so that it adds up to 1 again.
fn renormalise(p: &[f64]) -> Vec<f64> {
    let mut total = 0.0;
    for &value in p {
        total += value;
    }
    p.iter().map(|&value| value / total).collect()
}

/// Probabilities in proportion to e^(score / temperature). At temperature 0 the top score takes everything.
fn softmax(scores: &[f64], temperature: f64) -> Vec<f64> {
    let mut top = 0;
    for i in 1..scores.len() {
        if scores[i] > scores[top] {
            top = i;
        }
    }
    let mut raised = Vec::new();
    if temperature <= 0.0 {
        for i in 0..scores.len() {
            raised.push(if i == top { 1.0 } else { 0.0 });
        }
        return raised;
    }
    // Subtracting the largest score first keeps exp from overflowing; the common factor cancels in the division.
    for &score in scores {
        raised.push(fmath::exp((score - scores[top]) / temperature));
    }
    renormalise(&raised)
}

/// The tokens that still have a chance, most likely first; equally likely ones in table order.
fn ranked(p: &[f64]) -> Vec<usize> {
    let mut order: Vec<usize> = Vec::new();
    for i in 0..p.len() {
        if p[i] > 0.0 {
            let mut at = order.len();
            while at > 0 && p[order[at - 1]] < p[i] {
                at -= 1;
            }
            order.insert(at, i);
        }
    }
    order
}

/// Keep only the k most likely tokens.
fn top_k(p: &[f64], k: usize) -> Vec<f64> {
    let mut kept = vec![0.0; p.len()];
    let order = ranked(p);
    for &i in order.iter().take(k) {
        kept[i] = p[i];
    }
    renormalise(&kept)
}

/// Keep the smallest set of most likely tokens whose probabilities add up to at least `mass` (the nucleus).
fn top_p(p: &[f64], mass: f64) -> Vec<f64> {
    let mut kept = vec![0.0; p.len()];
    let mut total = 0.0;
    for i in ranked(p) {
        kept[i] = p[i];
        total += p[i];
        if total >= mass {
            break;
        }
    }
    renormalise(&kept)
}

/// The token whose slice of the line from 0 to 1 holds `draw`: slices are laid end to end in table order.
fn pick(p: &[f64], draw: f64) -> usize {
    let mut chosen = None;
    let mut cumulative = 0.0;
    for (i, &value) in p.iter().enumerate() {
        if value > 0.0 {
            cumulative += value;
            chosen = Some(i);
            if draw < cumulative {
                break;
            }
        }
    }
    chosen.unwrap()
}

/// The probabilities as the outline of a bar chart: bar i stands on the stretch from i to i + 1.
fn outline(p: &[f64]) -> Outline {
    let mut line = vec![(0.0, 0.0)];
    for (i, &value) in p.iter().enumerate() {
        line.push((i as f64, value));
        line.push(((i + 1) as f64, value));
    }
    line.push((p.len() as f64, 0.0));
    line
}

/// Add a row to the table for a distribution; a token that was cut off gets no number.
fn show(table: &mut TracedGrid, label: &str, p: &[f64]) {
    let row = table.add_labelled_row(label);
    for (i, &value) in p.iter().enumerate() {
        if value > 0.0 {
            table.set_real(row, i, value);
        }
    }
}

/// Mark the tokens that a cut-off removed.
fn cut(plane: &TracedPlane, dots: &[usize], before: &[f64], after: &[f64]) {
    let mut gone = Vec::new();
    for i in 0..before.len() {
        if before[i] > 0.0 && after[i] == 0.0 {
            gone.push(dots[i]);
        }
    }
    if !gone.is_empty() {
        plane.mark_all(&gone, "rejected");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut table = t.grid("scores", &input["scores"]);
    let tokens = input["scores"]["col_labels"].as_string_vec();
    let n = tokens.len();
    let mut scores = Vec::new();
    for i in 0..n {
        scores.push(table.real_value(0, i));
    }
    let mut plane = t.plane("distribution", &input["plane"]);
    let mut dots = Vec::new();
    for (i, token) in tokens.iter().enumerate() {
        dots.push(plane.add_with(i as f64 + 0.5, 0.0, token.as_str(), "dot"));
    }
    t.legend("path", "Sampled from");
    t.legend("rejected", "Cut off");

    // The same scores at several temperatures: low sharpens the distribution, high flattens it.
    let compared = input["compare"].as_f64_vec();
    for (k, &temperature) in compared.iter().enumerate() {
        let name = format!("T = {}", decimal(temperature));
        let colour = COLOURS[k % COLOURS.len()];
        t.legend(colour, &name);
        let p = softmax(&scores, temperature);
        show(&mut table, &name, &p);
        plane.path(&name, &outline(&p), false, colour);
    }

    // The distribution to draw from: the chosen temperature, then the cut-offs.
    let temperature = input["temperature"].as_f64();
    t.set("temperature", temperature);
    let mut p = softmax(&scores, temperature);
    let mut shown = false;
    for &other in &compared {
        shown = shown || other == temperature;
    }
    if !shown {
        show(&mut table, &format!("T = {}", decimal(temperature)), &p);
    }
    plane.path("sampled from", &outline(&p), false, "path");
    let k = input["top_k"].as_i64();
    if 0 < k && k < n as i64 {
        t.set("top-k", k);
        let kept = top_k(&p, k as usize);
        cut(&plane, &dots, &p, &kept);
        p = kept;
        show(&mut table, &format!("top-k {k}"), &p);
        plane.path("sampled from", &outline(&p), false, "path");
    }
    let mass = input["top_p"].as_f64();
    if mass < 1.0 {
        t.set("top-p", mass);
        let kept = top_p(&p, mass);
        cut(&plane, &dots, &p, &kept);
        p = kept;
        show(&mut table, &format!("top-p {}", decimal(mass)), &p);
        plane.path("sampled from", &outline(&p), false, "path");
    }

    // The same prompt, sampled again and again.
    let draws = input["draws"].as_i64();
    if draws == 0 {
        return;
    }
    let mut prng = Prng::new(input["seed"].as_i64() as u64);
    let mut numbers = Vec::new();
    for d in 0..draws {
        numbers.push((d + 1).to_string());
    }
    let mut outputs = t.table("outputs", &["token"], &numbers);
    let tally = table.add_labelled_row("times drawn");
    let mut counts = vec![0i64; tokens.len()];
    for d in 0..draws {
        let draw = prng.next_double();
        t.set("draw", draw);
        let chosen = pick(&p, draw);
        plane.probe(dots[chosen]);
        counts[chosen] += 1;
        table.set(tally, chosen, counts[chosen]);
        outputs.set_text(0, d, &tokens[chosen]);
    }
    let mut different = 0;
    for &count in &counts {
        if count > 0 {
            different += 1;
        }
    }
    t.note(format!(
        "{} draws from the same scores gave {} different token{}",
        draws,
        different,
        if different == 1 { "" } else { "s" }
    ));
}
