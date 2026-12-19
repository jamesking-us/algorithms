//! Asymmetric numeral systems (rANS): the whole message lives in one integer, the state. Coding a
//! symbol of frequency f out of a total M multiplies the state by about M / f, so it gains about
//! log2(M / f) bits; renormalising shifts low bits out to a stream so the state stays small.
//!
//! The encoder works through the message backwards and the decoder pops the symbols off forwards,
//! reading the shifted-out bits back in the opposite order, like a stack. Everything is integer
//! arithmetic: frequencies out of a small total, a state below 2 * LOWER.

use algoviz::prelude::*;

const FREQ: usize = 0; // the rows of the model
const START: usize = 1;
const HUFFMAN: usize = 2;
const SCALE: i64 = 2; // the state is kept in [LOWER, 2 * LOWER) with LOWER = SCALE * total

/// The value in binary digits, most significant first.
fn binary(mut value: i64) -> String {
    let mut digits = String::new();
    while value > 0 {
        digits.insert(0, if value % 2 == 1 { '1' } else { '0' });
        value /= 2;
    }
    if digits.is_empty() { "0".to_string() } else { digits }
}

/// The code length of each symbol in a Huffman code for these frequencies, for comparison.
///
/// Merge the two lightest groups until one is left; every merge adds a bit to each symbol in
/// them. Ties go to the group that comes first.
fn huffman_lengths(freqs: &[i64]) -> Vec<i64> {
    let mut groups: Vec<Vec<usize>> = (0..freqs.len()).map(|s| vec![s]).collect();
    let mut weights = freqs.to_vec();
    let mut lengths = vec![0; freqs.len()];
    while groups.len() > 1 {
        let mut a = 0;
        for g in 1..groups.len() {
            if weights[g] < weights[a] {
                a = g;
            }
        }
        let mut b = if a == 0 { 1 } else { 0 };
        for g in 0..groups.len() {
            if g != a && weights[g] < weights[b] {
                b = g;
            }
        }
        let (first, second) = (a.min(b), a.max(b));
        for &s in &groups[a] {
            lengths[s] += 1;
        }
        for &s in &groups[b] {
            lengths[s] += 1;
        }
        let moved = groups.remove(second);
        groups[first].extend(moved);
        weights[first] += weights[second];
        weights.remove(second);
    }
    lengths.iter().map(|&length| length.max(1)).collect()
}

/// Each symbol's frequency, where its slots start, and its Huffman code length.
fn build_model(symbols: &str, freqs: &[i64], t: &Tracer) -> TracedGrid {
    let labels: Vec<String> = symbols.chars().map(|ch| ch.to_string()).collect();
    let mut model = t.table("model", &["freq", "start", "Huffman bits"], &labels);
    let lengths = huffman_lengths(freqs);
    let mut below = 0;
    for column in 0..symbols.len() {
        model.set(FREQ, column, freqs[column]);
        model.set(START, column, below);
        model.set(HUFFMAN, column, lengths[column]);
        below += freqs[column];
    }
    model
}

fn column_of(symbols: &str, ch: char) -> usize {
    symbols.find(ch).unwrap()
}

/// Push the symbols onto the state, last symbol first. Returns the final state.
#[allow(clippy::too_many_arguments)]
fn encode(
    message: &TracedText,
    symbols: &str,
    model: &TracedGrid,
    total: i64,
    slots: &TracedText,
    state: &mut TracedText,
    bits: &mut TracedText,
    t: &Tracer,
) -> i64 {
    let lower = SCALE * total;
    let mut x = lower;
    for i in (0..message.size()).rev() {
        let column = column_of(symbols, message.get(i));
        let f = model.get(FREQ, column);
        let start = model.get(START, column);
        // Renormalise: shift bits out until coding the symbol will land in [lower, 2 * lower).
        while x >= 2 * SCALE * f {
            let bit = x % 2;
            x /= 2;
            let last = state.size() - 1;
            state.remove(last, 1);
            bits.append(&bit.to_string());
        }
        // The symbol's x-th slot: x / f full rounds of the total, then slot x % f of its own.
        x = (x / f) * total + start + x % f;
        let size = state.size();
        state.splice(0, size, &binary(x));
        slots.pointer("slot", x % total);
        t.set("state", x);
        message.mark(i, "done");
    }
    x
}

/// Pop the symbols off the state, first symbol first, reading bits back in from the end of the stream.
#[allow(clippy::too_many_arguments)]
fn decode(
    mut x: i64,
    count: usize,
    symbols: &str,
    model: &TracedGrid,
    total: i64,
    slots: &TracedText,
    state: &mut TracedText,
    bits: &mut TracedText,
    decoded: &mut TracedText,
    t: &Tracer,
) -> i64 {
    let lower = SCALE * total;
    for _ in 0..count {
        let slot = x % total;
        slots.pointer("slot", slot);
        let symbol = slots.get(slot); // the slot says which symbol was pushed last
        let column = column_of(symbols, symbol);
        let f = model.get(FREQ, column);
        let start = model.get(START, column);
        x = f * (x / total) + slot - start;
        let size = state.size();
        state.splice(0, size, &binary(x));
        decoded.append(&symbol.to_string());
        while x < lower {
            let last = bits.size() - 1;
            let bit = bits.peek(last) as i64 - '0' as i64;
            bits.remove(last, 1);
            x = 2 * x + bit;
            state.append(&bit.to_string());
        }
        t.set("state", x);
    }
    x
}

/// The number to two decimal places, written the same way in every language.
fn decimal(value: f64) -> String {
    let hundredths = (value * 100.0 + 0.5) as i64;
    format!("{}.{}{}", hundredths / 100, hundredths % 100 / 10, hundredths % 10)
}

pub fn run(input: &Json, t: &Tracer) {
    let symbols = input["symbols"].as_str();
    let freqs = input["freqs"].as_i64_vec();
    t.legend("done", "Coded");
    let model = build_model(symbols, &freqs, t);
    let total: i64 = freqs.iter().sum();
    let mut all_slots = String::new();
    for (s, ch) in symbols.chars().enumerate() {
        all_slots += &ch.to_string().repeat(freqs[s] as usize);
    }
    let slots = t.text("slots", all_slots);
    let message = t.text("message", input["message"].as_str());
    let mut state = t.text("state", binary(SCALE * total));
    let mut bits = t.text("bits", "");
    t.set("state", SCALE * total);
    let mut x = encode(&message, symbols, &model, total, &slots, &mut state, &mut bits, t);

    // Sizes: the bits shifted out, plus the final state without its leading 1, which is always there.
    let state_bits = binary(SCALE * total).len() - 1;
    let ans = bits.size() + state_bits;
    let mut huffman = 0;
    let mut entropy = 0.0;
    for ch in message.as_str().chars() {
        let column = column_of(symbols, ch);
        huffman += model.value(HUFFMAN, column);
        entropy += (fmath::log(total as f64) - fmath::log(freqs[column] as f64)) / fmath::log(2.0);
    }
    t.set("rANS bits", ans);
    t.set("Huffman bits", huffman);
    t.set("entropy", decimal(entropy));
    t.note(format!(
        "{} symbols: {} bits shifted out and {state_bits} for the state, {ans} in all; Huffman needs {huffman}, the entropy is {}",
        message.size(),
        bits.size(),
        decimal(entropy)
    ));

    let mut decoded = t.text("decoded", "");
    x = decode(x, message.size(), symbols, &model, total, &slots, &mut state, &mut bits, &mut decoded, t);
    t.note(format!("The state is back at {x}, where encoding began, and every bit has been read back"));
}
