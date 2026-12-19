//! Word embeddings by skip-gram with negative sampling: words that appear in the same contexts end up near each other.
//!
//! Every word has two short vectors: an embedding v, drawn on the plane, used when the word is in the centre,
//! and a context vector u, used when it is a neighbour. For each word in the corpus and each neighbour within
//! the window, training raises sigmoid(u_neighbour . v_word) towards 1, and for a few words drawn at random from
//! the corpus (negative samples) lowers sigmoid(u_sample . v_word) towards 0. Two words that keep the same
//! company are pulled towards the same context vectors, so their embeddings move together.

use algoviz::prelude::*;

type Pair = [f64; 2];

/// An embedding and a context vector, each two numbers, for every word of the vocabulary.
struct Embeddings {
    vectors: Vec<Pair>,
    contexts: Vec<Pair>,
}

impl Embeddings {
    fn new(words: usize, prng: &mut Prng) -> Embeddings {
        // Small random starting vectors: identical vectors would get identical updates for ever.
        let mut vectors = Vec::new();
        for _ in 0..words {
            let x = prng.next_double() - 0.5;
            let y = prng.next_double() - 0.5;
            vectors.push([x, y]);
        }
        let mut contexts = Vec::new();
        for _ in 0..words {
            let x = prng.next_double() - 0.5;
            let y = prng.next_double() - 0.5;
            contexts.push([x, y]);
        }
        Embeddings { vectors, contexts }
    }

    /// sigmoid(u_context . v_word): the model's belief that `context` appears near `word`.
    fn score(&self, word: usize, context: usize) -> f64 {
        let v = &self.vectors[word];
        let u = &self.contexts[context];
        fmath::sigmoid(u[0] * v[0] + u[1] * v[1])
    }

    /// One logistic-regression step on the pair: label 1 for a true neighbour, 0 for a negative sample.
    /// Moves the context vector now and adds the embedding's share to `step`. Returns the pair's loss.
    fn update(&mut self, word: usize, context: usize, label: f64, rate: f64, step: &mut Pair) -> f64 {
        let p = self.score(word, context);
        let error = p - label; // the slope of the cross-entropy with respect to u . v
        let v = self.vectors[word];
        let u = &mut self.contexts[context];
        step[0] -= rate * error * u[0];
        step[1] -= rate * error * u[1];
        u[0] -= rate * error * v[0];
        u[1] -= rate * error * v[1];
        if label == 1.0 {
            return -fmath::log(p.max(1e-12));
        }
        -fmath::log((1.0 - p).max(1e-12))
    }
}

/// Every (centre, neighbour) pair within `window` places of each other in the same sentence, in reading order.
fn pairs(sentences: &[Vec<usize>], window: i64) -> Vec<(usize, usize)> {
    let mut result = Vec::new();
    for sentence in sentences {
        let length = sentence.len() as i64;
        for i in 0..length {
            for j in i - window..=i + window {
                if j != i && j >= 0 && j < length {
                    result.push((sentence[i as usize], sentence[j as usize]));
                }
            }
        }
    }
    result
}

/// One pass over every pair. Returns the average loss per pair.
#[allow(clippy::too_many_arguments)]
fn epoch(
    model: &mut Embeddings,
    training: &[(usize, usize)],
    corpus: &[usize],
    negatives: i64,
    rate: f64,
    plane: &mut TracedPlane,
    points: &[usize],
    prng: &mut Prng,
) -> f64 {
    let mut total = 0.0;
    for &(word, context) in training {
        plane.pair(points[word], points[context]);
        let mut step = [0.0, 0.0];
        total += model.update(word, context, 1.0, rate, &mut step);
        for _ in 0..negatives {
            // A negative sample is a word drawn from the corpus, so frequent words are drawn more often.
            let sample = corpus[prng.next_int(corpus.len())];
            if sample != context {
                total += model.update(word, sample, 0.0, rate, &mut step);
            }
        }
        let v = &mut model.vectors[word];
        v[0] += step[0];
        v[1] += step[1];
        plane.move_to(points[word], v[0], v[1]);
    }
    total / training.len() as f64
}

pub fn run(input: &Json, t: &Tracer) {
    let mut vocabulary: Vec<String> = Vec::new();
    let mut sentences: Vec<Vec<usize>> = Vec::new();
    for text in input["sentences"].as_array() {
        let mut sentence = Vec::new();
        for token in text.as_str().split(' ') {
            let found = match vocabulary.iter().position(|w| w == token) {
                Some(found) => found,
                None => {
                    vocabulary.push(token.to_string());
                    vocabulary.len() - 1
                }
            };
            sentence.push(found);
        }
        sentences.push(sentence);
    }
    let corpus: Vec<usize> = sentences.iter().flatten().copied().collect();
    let training = pairs(&sentences, input["window"].as_i64());
    let mut prng = Prng::new(input["seed"].as_u64());
    let words = vocabulary.len();
    let mut model = Embeddings::new(words, &mut prng);

    let mut plane = t.plane("embeddings", &input["plane"]);
    let mut points = Vec::new();
    for w in 0..words {
        let point = plane.add_with(model.vectors[w][0], model.vectors[w][1], vocabulary[w].as_str(), "dot");
        plane.group(point, input["groups"][w].as_i64());
        points.push(point);
    }
    let chart = t.plot("loss", &["loss"], "epoch", "loss per pair");
    t.set("pairs", training.len());
    let negatives = input["negatives"].as_i64();
    let rate = input["rate"].as_f64();
    let epochs = input["epochs"].as_i64();
    let every = input["every"].as_i64();
    for e in 1..=epochs {
        let loss = epoch(&mut model, &training, &corpus, negatives, rate, &mut plane, &points, &mut prng);
        if e == 1 {
            t.note("Later epochs repeat exactly these steps. From here on the words are redrawn every few epochs");
            t.pause(); // training goes on, but its steps are no longer recorded
        }
        if e % every == 0 || e == epochs {
            t.resume();
            t.set("epoch", e);
            for w in 0..words {
                plane.move_to(points[w], model.vectors[w][0], model.vectors[w][1]);
            }
            chart.add("loss", e, loss);
            t.pause();
        }
    }
    t.resume();
}
