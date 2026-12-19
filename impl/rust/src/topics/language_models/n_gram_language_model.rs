//! A bigram language model: count which token follows which, turn the counts into probabilities, and write text one token at a time.

use algoviz::prelude::*;

const END: &str = "END"; // the token that closes every sentence of the corpus, and stops generation when it is chosen

type Tokens = Vec<String>;

/// The place of a token in a list, or -1.
fn index_of(tokens: &Tokens, token: &str) -> i64 {
    match tokens.iter().position(|x| x == token) {
        Some(k) => k as i64,
        None => -1,
    }
}

/// The tokens of a text. Here a token is a word: a stretch between spaces.
fn split_tokens(text: &str) -> Tokens {
    let mut tokens = Vec::new();
    let mut token = String::new();
    for ch in text.chars() {
        if ch != ' ' {
            token.push(ch);
        } else if !token.is_empty() {
            tokens.push(token.clone());
            token.clear();
        }
    }
    if !token.is_empty() {
        tokens.push(token);
    }
    tokens
}

/// Add one to counts[a][b] for every token b that directly follows a token a. The sentence ends with END.
fn count_bigrams(sentence: &Tokens, vocabulary: &Tokens, counts: &mut TracedGrid) {
    let mut tokens = sentence.clone();
    tokens.push(END.to_string());
    for i in 0..tokens.len() - 1 {
        let row = index_of(vocabulary, &tokens[i]);
        let col = index_of(vocabulary, &tokens[i + 1]);
        counts.set(row, col, counts.value(row, col) + 1);
    }
}

/// Divide every count by the total of its row: row a becomes the chance of each token coming after a.
fn normalise(counts: &TracedGrid, probabilities: &mut TracedGrid) {
    for row in 0..counts.rows() {
        let mut total = 0;
        for col in 0..counts.cols() {
            total += counts.value(row, col);
        }
        for col in 0..counts.cols() {
            if counts.value(row, col) > 0 {
                probabilities.set_real(row, col, counts.value(row, col) as f64 / total as f64);
            }
        }
    }
}

/// Greedy choice: the token with the largest probability in the row; the earliest of several equal.
fn most_likely(probabilities: &TracedGrid, row: i64) -> i64 {
    let mut best = -1;
    let mut best_p = 0.0;
    for col in 0..probabilities.cols() as i64 {
        if probabilities.real_value(row, col) == 0.0 {
            continue; // never seen after this token
        }
        let p = probabilities.get_real(row, col);
        if p > best_p {
            best = col;
            best_p = p;
        }
    }
    best
}

/// Sampled choice: walk along the row adding up probabilities, and stop where the total passes `draw`.
fn sample(probabilities: &TracedGrid, row: i64, draw: f64) -> i64 {
    let mut chosen = -1;
    let mut cumulative = 0.0;
    for col in 0..probabilities.cols() as i64 {
        if probabilities.real_value(row, col) == 0.0 {
            continue;
        }
        cumulative += probabilities.get_real(row, col);
        chosen = col;
        if draw < cumulative {
            break;
        }
    }
    chosen
}

/// Extend the prompt one token at a time until END is chosen or `max_tokens` tokens have been written.
///
/// Each choice looks at one row of the table, the row of the last token: that token is the whole
/// context window of a bigram model.
#[allow(clippy::too_many_arguments)]
fn generate(
    prompt: &Tokens,
    vocabulary: &Tokens,
    probabilities: &TracedGrid,
    output: &mut TracedGrid,
    max_tokens: i64,
    greedy: bool,
    prng: &mut Prng,
    t: &Tracer,
) -> Tokens {
    let mut text = prompt.clone();
    for (i, token) in text.iter().enumerate() {
        output.set_text(0, i, token);
        output.mark(0, i, "visited");
    }
    for made in 0..max_tokens {
        let last = text.len() - 1;
        let row = index_of(vocabulary, &text[last]);
        if row < 0 || row >= probabilities.rows() as i64 {
            output.mark(0, last, "rejected");
            t.note(format!("The corpus never used {}: the model has no counts to go on and stops", text[last]));
            return text;
        }
        output.mark(0, last, "active");
        let col = if greedy {
            most_likely(probabilities, row)
        } else {
            let draw = prng.next_double();
            t.set("draw", draw);
            sample(probabilities, row, draw)
        };
        probabilities.mark(row, col, "path");
        output.mark(0, last, if last < prompt.len() { "visited" } else { "idle" });
        let chosen = &vocabulary[col as usize];
        text.push(chosen.clone());
        output.set_text(0, last + 1, chosen);
        t.set("tokens written", made + 1);
        if chosen == END {
            output.mark(0, last + 1, "done");
            return text;
        }
    }
    t.note(format!("The limit of {max_tokens} output tokens is reached: the text is cut off without an end token"));
    text
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("visited", "Prompt");
    t.legend("active", "Context: the last token");
    t.legend("path", "Chosen");
    t.legend("done", "End token");
    t.legend("rejected", "Unknown token");
    let mut sentences: Vec<Tokens> = Vec::new();
    for sentence in input["corpus"].as_array() {
        sentences.push(split_tokens(sentence.as_str()));
    }
    let mut vocabulary: Tokens = Vec::new(); // every token of the corpus in the order first met, then END
    for sentence in &sentences {
        for token in sentence {
            if index_of(&vocabulary, token) < 0 {
                vocabulary.push(token.clone());
            }
        }
    }
    let words = vocabulary.clone();
    vocabulary.push(END.to_string());
    let prompt = split_tokens(input["prompt"].as_str());
    let max_tokens = input["max_tokens"].as_i64();

    let mut counts = t.table("counts", &words, &vocabulary);
    for (s, sentence) in sentences.iter().enumerate() {
        let joined = sentence.join(" ");
        t.note(format!("Sentence {}: {}", s + 1, joined));
        count_bigrams(sentence, &vocabulary, &mut counts);
    }
    let mut probabilities = t.table("probabilities", &words, &vocabulary);
    normalise(&counts, &mut probabilities);

    let mut places = Vec::new();
    for i in 0..prompt.len() as i64 + max_tokens {
        places.push((i + 1).to_string());
    }
    let mut output = t.table("output", &["token"], &places);
    t.set("max output tokens", max_tokens);
    let mut prng = Prng::new(input["seed"].as_i64() as u64);
    generate(
        &prompt,
        &vocabulary,
        &probabilities,
        &mut output,
        max_tokens,
        input["mode"].as_str() == "greedy",
        &mut prng,
        t,
    );
}
