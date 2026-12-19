//! Watermarking generated text with a green list: before each token is chosen, a hash of the token
//! before it splits the vocabulary into a green and a red part, and green tokens get a bonus on their
//! scores. A detector that knows the hash, but not the model, counts the green tokens of a text: far
//! more of them than chance would give means the text carries the watermark.
//!
//! The "model" is a scripted table of scores, one column per step: no language model runs here.

use algoviz::prelude::*;

const FNV_OFFSET: u32 = 2166136261;
const FNV_PRIME: u32 = 16777619;

const TOKEN: usize = 0; // the rows of the text table
const GREENS: usize = 1;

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

/// The 32-bit FNV-1a hash of the characters of `text`.
fn fnv1a(text: &str) -> u32 {
    let mut h = FNV_OFFSET;
    for &ch in text.as_bytes() {
        h ^= ch as u32;
        h = h.wrapping_mul(FNV_PRIME);
    }
    h
}

/// Is `token` on the green list that follows `previous`? The hash decides, so anyone with the key can tell.
fn is_green(key: &str, previous: &str, token: &str, green_percent: i64) -> bool {
    (fnv1a(&format!("{key} {previous} {token}")) % 100) < green_percent as u32
}

/// Newton's method: replace a guess r by the mean of r and x / r, again and again.
fn square_root(x: f64) -> f64 {
    if x <= 0.0 {
        return 0.0;
    }
    let mut r = if x > 1.0 { x } else { 1.0 };
    for _ in 0..40 {
        r = (r + x / r) / 2.0;
    }
    r
}

/// How many standard deviations the green count lies above what unmarked text would give.
fn z_score(greens: i64, count: i64, green_percent: i64) -> f64 {
    let share = green_percent as f64 / 100.0;
    let expected = count as f64 * share;
    let deviation = square_root(count as f64 * share * (1.0 - share));
    (greens as f64 - expected) / deviation
}

/// The settings shared by generation and detection.
struct Mark<'a> {
    key: &'a str,
    start: &'a str,
    green_percent: i64,
}

/// Pick the top-scoring token at every step. With a bias, green tokens score that much more.
fn generate(
    scores: &TracedGrid,
    vocabulary: &[String],
    mark: &Mark,
    bias: i64,
    shown: &mut TracedGrid,
    t: &Tracer,
) -> Vec<String> {
    let mut text = Vec::new();
    let mut previous = mark.start.to_string();
    let mut changed = 0;
    let size = vocabulary.len();
    for step in 0..scores.cols() {
        let mut best: Option<usize> = None;
        let mut best_score = 0;
        let mut plain = 0;
        for v in 0..size {
            let mut score = scores.value(v, step);
            if score > scores.value(plain, step) {
                plain = v;
            }
            if bias > 0 && is_green(mark.key, &previous, &vocabulary[v], mark.green_percent) {
                scores.mark(v, step, "visited");
                score += bias;
            }
            if best.is_none() || score > best_score {
                best = Some(v);
                best_score = score;
            }
        }
        let best = best.expect("an empty vocabulary");
        let chosen = &vocabulary[best];
        if bias == 0 {
            scores.mark(best, step, "path");
        } else if is_green(mark.key, &previous, chosen, mark.green_percent) {
            scores.mark(best, step, "done");
        } else {
            scores.mark(best, step, "rejected");
        }
        if best != plain {
            changed += 1;
            t.set("choices changed by the watermark", changed);
        }
        previous = chosen.clone();
        text.push(previous.clone());
        shown.set_text(TOKEN, step, &previous);
    }
    text
}

/// Count the green tokens of a text and score the count. Needs the key and the text, not the model.
fn detect(
    text: &[String],
    mark: &Mark,
    threshold: f64,
    shown: &mut TracedGrid,
    chart: &TracedPlot,
    t: &Tracer,
) -> (i64, f64) {
    let count = text.len() as i64;
    chart.add("threshold", 1, threshold);
    chart.add("threshold", count.max(2), threshold);
    let mut greens = 0;
    let mut z = 0.0;
    let mut previous = mark.start;
    for (i, token) in text.iter().enumerate() {
        let green = is_green(mark.key, previous, token, mark.green_percent);
        if green {
            greens += 1;
        }
        shown.set(GREENS, i, greens);
        shown.mark(GREENS, i, if green { "done" } else { "rejected" });
        z = z_score(greens, i as i64 + 1, mark.green_percent);
        chart.add("z-score", i + 1, z);
        previous = token;
    }
    t.set("green tokens", greens);
    t.set("z-score", decimal(z));
    (greens, z)
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("visited", "On the green list");
    t.legend("done", "Green token");
    t.legend("rejected", "Red token");
    t.legend("path", "Chosen, no watermark");
    t.legend("frontier", "Swapped afterwards");
    let scores = t.grid("scores", &input["scores"]);
    let vocabulary = input["scores"]["row_labels"].as_string_vec();
    let mark = Mark {
        key: input["key"].as_str(),
        start: input["start"].as_str(),
        green_percent: input["green_percent"].as_i64(),
    };
    let bias = input["bias"].as_i64();
    let threshold = input["threshold"].as_f64();
    let steps = input["scores"]["col_labels"].as_string_vec();
    let mut shown = t.table("text", &["token", "greens so far"], &steps);
    let chart = t.plot("detector", &["z-score", "threshold"], "tokens read", "z-score");
    t.set("bias", bias);

    let mut text = generate(&scores, &vocabulary, &mark, bias, &mut shown, t);

    // Somebody rewrites a few words before the text reaches the detector.
    for edit in input["edits"].as_array() {
        let at = edit[0].as_usize();
        text[at] = edit[1].as_str().to_string();
        shown.set_text(TOKEN, at, edit[1].as_str());
        shown.mark(TOKEN, at, "frontier");
    }

    let (greens, z) = detect(&text, &mark, threshold, &mut shown, &chart, t);
    let count = text.len() as i64;
    let most = z_score(count, count, mark.green_percent);
    let found = format!("{greens} of {count} tokens are green: z = {}", decimal(z));
    if z >= threshold {
        t.note(format!("{found}, at or above {}. Watermark detected", decimal(threshold)));
    } else if most < threshold {
        t.note(format!(
            "{found}. Too short to tell: even {count} green tokens out of {count} would only give z = {}",
            decimal(most)
        ));
    } else {
        t.note(format!("{found}, below {}. No watermark detected", decimal(threshold)));
    }
}
