//! Byte-pair encoding: build a vocabulary by merging the most frequent pair of neighbouring symbols, over and over, then split new text with the same merges.

use algoviz::prelude::*;

// The rows of the pair table: one column for each pair.
const LEFT: usize = 0;
const RIGHT: usize = 1;
const COUNT: usize = 2;
// The rows of the vocabulary: one column for each token id.
const TOKEN: usize = 0;
const FROM_LEFT: usize = 1;
const FROM_RIGHT: usize = 2;
const UNKNOWN: i64 = -1; // the id of a symbol the vocabulary does not have

type Symbols = Vec<String>;
type Pair = (String, String);

/// The place of an item in a list, or -1.
fn index_of<T: PartialEq>(items: &[T], item: &T) -> i64 {
    match items.iter().position(|x| x == item) {
        Some(k) => k as i64,
        None => -1,
    }
}

/// A table of short texts that rewrites only the cells whose content changes.
struct Sheet {
    table: TracedGrid,
    shown: Vec<Symbols>,
}

impl Sheet {
    fn new(table: TracedGrid) -> Sheet {
        let shown = vec![vec![String::new(); table.cols()]; table.rows()];
        Sheet { table, shown }
    }

    fn write(&mut self, r: usize, c: usize, text: &str) {
        if self.shown[r][c] == text {
            return;
        }
        self.shown[r][c] = text.to_string();
        if text.is_empty() {
            self.table.clear(r, c);
        } else {
            self.table.set_text(r, c, text);
        }
    }

    /// Show `symbols` from the left of row `r` and empty the cells after them.
    fn write_row(&mut self, r: usize, symbols: &Symbols) {
        for c in 0..self.table.cols() {
            self.write(r, c, if c < symbols.len() { &symbols[c] } else { "" });
        }
    }
}

/// The words of a text: the stretches between spaces.
fn split_words(text: &str) -> Symbols {
    let mut words = Vec::new();
    let mut word = String::new();
    for ch in text.chars() {
        if ch != ' ' {
            word.push(ch);
        } else if !word.is_empty() {
            words.push(word.clone());
            word.clear();
        }
    }
    if !word.is_empty() {
        words.push(word);
    }
    words
}

/// A word as its characters, each a symbol of its own.
fn characters(word: &str) -> Symbols {
    word.chars().map(|ch| ch.to_string()).collect()
}

/// Every pair of neighbouring symbols and how often it occurs in the corpus, in the order the pairs are first met.
///
/// A word that occurs `counts[w]` times adds that much for each place the pair occurs in it.
fn count_pairs(words: &[Symbols], counts: &[i64]) -> (Vec<Pair>, Vec<i64>) {
    let mut pairs: Vec<Pair> = Vec::new();
    let mut totals = Vec::new();
    for (w, symbols) in words.iter().enumerate() {
        for i in 0..symbols.len().saturating_sub(1) {
            let pair = (symbols[i].clone(), symbols[i + 1].clone());
            if index_of(&pairs, &pair) < 0 {
                pairs.push(pair.clone());
                totals.push(0);
            }
            totals[index_of(&pairs, &pair) as usize] += counts[w];
        }
    }
    (pairs, totals)
}

/// Replace each `left` followed by `right` with the one symbol `left + right`, scanning from the left.
fn merge(symbols: &Symbols, left: &str, right: &str) -> Symbols {
    let mut merged = Vec::new();
    let mut i = 0;
    while i < symbols.len() {
        if i + 1 < symbols.len() && symbols[i] == left && symbols[i + 1] == right {
            merged.push(format!("{left}{right}"));
            i += 2;
        } else {
            merged.push(symbols[i].clone());
            i += 1;
        }
    }
    merged
}

/// Merge the most frequent pair, at most `limit` times. Returns the merges in the order they were made.
///
/// `words` holds each distinct word as its list of symbols and is rewritten in place; every merge
/// adds its new symbol to `tokens`, so a token's id is its place in that list.
#[allow(clippy::too_many_arguments)]
fn train(
    words: &mut [Symbols],
    counts: &[i64],
    limit: i64,
    tokens: &mut Symbols,
    word_sheet: &mut Sheet,
    pair_sheet: &mut Sheet,
    vocabulary: &mut TracedGrid,
    t: &Tracer,
) -> Vec<Pair> {
    let mut merges: Vec<Pair> = Vec::new();
    while (merges.len() as i64) < limit {
        let (pairs, totals) = count_pairs(words, counts);
        let found = pairs.len();
        for k in 0..pair_sheet.table.cols() {
            pair_sheet.write(LEFT, k, if k < found { &pairs[k].0 } else { "" });
            pair_sheet.write(RIGHT, k, if k < found { &pairs[k].1 } else { "" });
            pair_sheet.write(COUNT, k, &if k < found { totals[k].to_string() } else { String::new() });
        }
        if found == 0 {
            t.note("Every word is one token: there is no pair left to merge");
            break;
        }
        let mut best = 0; // the most frequent pair; of several equally frequent, the one met first
        for k in 1..found {
            if totals[k] > totals[best] {
                best = k;
            }
        }
        let left = pairs[best].0.clone();
        let right = pairs[best].1.clone();
        pair_sheet.table.mark(COUNT, best, "pivot");
        merges.push((left.clone(), right.clone()));
        t.set("merges", merges.len());
        let token = tokens.len();
        tokens.push(format!("{left}{right}"));
        vocabulary.set_text(TOKEN, token, &format!("{left}{right}"));
        vocabulary.set_text(FROM_LEFT, token, &left);
        vocabulary.set_text(FROM_RIGHT, token, &right);
        for (w, word) in words.iter_mut().enumerate() {
            *word = merge(word, &left, &right);
            word_sheet.write_row(w, word);
        }
        pair_sheet.table.mark(COUNT, best, "idle");
    }
    merges
}

/// Split each word into characters, then apply the merges in the order they were learned. Returns the token ids.
///
/// `base` is the number of single characters in the vocabulary, so merge m made token `base + m`.
#[allow(clippy::too_many_arguments)]
fn encode(
    text: &Symbols,
    merges: &[Pair],
    tokens: &Symbols,
    base: usize,
    sheet: &mut Sheet,
    vocabulary: &TracedGrid,
    ids: &mut TracedList<i64>,
    t: &Tracer,
) -> Vec<i64> {
    let mut words: Vec<Symbols> = Vec::new();
    for word in text {
        words.push(characters(word));
    }
    for (w, word) in words.iter().enumerate() {
        sheet.write_row(w, word);
    }
    for (m, (left, right)) in merges.iter().enumerate() {
        vocabulary.mark(TOKEN, base + m, "active");
        let mut used = false;
        for (w, word) in words.iter_mut().enumerate() {
            let merged = merge(word, left, right);
            if merged.len() < word.len() {
                used = true;
                *word = merged;
                sheet.write_row(w, word);
            }
        }
        vocabulary.mark(TOKEN, base + m, if used { "visited" } else { "idle" });
    }
    let mut encoded = Vec::new();
    for (w, word) in words.iter().enumerate() {
        let mut parts = String::new();
        for (c, symbol) in word.iter().enumerate() {
            let token = index_of(tokens, symbol);
            if token == UNKNOWN {
                sheet.table.mark(w, c, "rejected"); // a character the training text never had
            }
            ids.append(token);
            encoded.push(token);
            parts += if c == 0 { "" } else { " + " };
            parts += symbol;
        }
        t.note(format!("{} = {}", text[w], parts));
    }
    encoded
}

/// The labels 1, 2, ... (or 0, 1, ... if `first` is 0) for the columns of a table.
fn numbered(count: usize, first: usize) -> Vec<String> {
    (0..count).map(|k| (k + first).to_string()).collect()
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("pivot", "Most frequent pair");
    t.legend("active", "Merge being applied");
    t.legend("visited", "Merge used");
    t.legend("rejected", "Not in the vocabulary");
    // The corpus as its distinct words, each with the number of times it occurs.
    let mut distinct: Symbols = Vec::new();
    let mut counts: Vec<i64> = Vec::new();
    for word in split_words(input["corpus"].as_str()) {
        if index_of(&distinct, &word) < 0 {
            distinct.push(word.clone());
            counts.push(0);
        }
        counts[index_of(&distinct, &word) as usize] += 1;
    }
    let mut words: Vec<Symbols> = distinct.iter().map(|word| characters(word)).collect();
    let limit = input["merges"].as_i64();

    // The vocabulary starts as the single characters, in the order they first appear.
    let mut tokens: Symbols = Vec::new();
    for symbols in &words {
        for ch in symbols {
            if index_of(&tokens, ch) < 0 {
                tokens.push(ch.clone());
            }
        }
    }
    let base = tokens.len();

    let mut longest = 0;
    let mut places = 0; // the number of neighbouring pairs in the corpus: no round can have more different pairs
    let mut labels = Vec::new();
    for (w, word) in distinct.iter().enumerate() {
        longest = longest.max(word.len());
        places += word.len() - 1;
        labels.push(format!("{} x{}", word, counts[w]));
    }
    let word_table = t.table("words", &labels, &numbered(longest, 1));
    let pair_table = t.table("pair counts", &["left", "right", "count"], &numbered(places.max(1), 1));
    let mut vocabulary = t.table("vocabulary", &["token", "left", "right"], &numbered(base + limit as usize, 0));
    let mut word_sheet = Sheet::new(word_table);
    let mut pair_sheet = Sheet::new(pair_table);
    for (w, word) in words.iter().enumerate() {
        word_sheet.write_row(w, word);
    }
    for (k, token) in tokens.iter().enumerate() {
        vocabulary.set_text(TOKEN, k, token);
    }
    let merges = train(&mut words, &counts, limit, &mut tokens, &mut word_sheet, &mut pair_sheet, &mut vocabulary, t);
    t.note(format!("Training is over: {} characters and {} merges make {} tokens", base, merges.len(), tokens.len()));

    let text = split_words(input["encode"].as_str());
    if text.is_empty() {
        return;
    }
    let mut widest = 0;
    for word in &text {
        widest = widest.max(word.len());
    }
    let encoding = t.table("encoding", &text, &numbered(widest, 1));
    let mut ids = t.list("token ids");
    let mut sheet = Sheet::new(encoding);
    encode(&text, &merges, &tokens, base, &mut sheet, &vocabulary, &mut ids, t);
}
