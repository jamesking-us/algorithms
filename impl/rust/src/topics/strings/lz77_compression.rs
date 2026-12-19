//! LZ77 compression: replace a stretch of text that occurred a little earlier with a reference back to it.

use algoviz::prelude::*;

const WINDOW: usize = 8; // how far back a match may start; real compressors look back tens of thousands of characters

/// A token says: copy `length` characters starting `offset` back from the end of what has
/// been written so far, then write the character `literal`.
struct Token {
    offset: usize,
    length: usize,
    literal: char,
}

/// A token as it is shown in the output.
fn written(token: &Token) -> String {
    format!("({},{},{})", token.offset, token.length, token.literal)
}

/// Turn the text into tokens, each a copy of something in the window followed by one new character.
fn compress(source: &TracedText, output: &mut TracedText) -> Vec<Token> {
    let n = source.size();
    let mut tokens = Vec::new();
    let mut position = 0; // everything before this is encoded
    while position < n {
        if position > 0 {
            source.range("window", position.saturating_sub(WINDOW), position - 1);
        }
        // Find the longest stretch starting in the window that repeats what starts at position.
        // It may run on past position, into the very text it is being compared with.
        let limit = n - 1 - position; // the last character is kept back to end the token
        let mut best_offset = 0;
        let mut best_length = 0;
        for offset in 1..=WINDOW.min(position) {
            // nearest first, so that it wins a tie
            let mut length = 0;
            while length < limit && source.equal(position - offset + length, source, position + length) {
                length += 1;
            }
            if length > best_length {
                best_offset = offset;
                best_length = length;
            }
        }
        if best_length > 0 {
            source.range("match", position - best_offset, position - best_offset + best_length - 1);
        }
        let literal = source.get(position + best_length);
        let token = Token { offset: best_offset, length: best_length, literal };
        output.append(&written(&token));
        tokens.push(token);
        for i in position..=position + best_length {
            source.mark(i, "done");
        }
        if best_length > 0 {
            source.range("match", 0, -1);
        }
        position += best_length + 1;
    }
    if n > 1 {
        source.range("window", 0, -1);
    }
    tokens
}

/// Rebuild the text from the tokens.
fn decompress(tokens: &[Token], output: &TracedText, decoded: &mut TracedText) -> String {
    let mut at = 0; // where the current token starts in the output
    for token in tokens {
        let width = written(token).len();
        output.range("token", at, at + width - 1);
        at += width;
        for _ in 0..token.length {
            // One character at a time: when length > offset this reads characters written a moment ago.
            let ch = decoded.get(decoded.size() - token.offset);
            decoded.append(&ch.to_string());
        }
        decoded.append(&token.literal.to_string());
    }
    decoded.as_str().to_string()
}

pub fn run(input: &Json, t: &Tracer) {
    let source = t.text("input", input["text"].as_str());
    let mut output = t.text("output", "");
    let tokens = compress(&source, &mut output);
    let mut decoded = t.text("decoded", "");
    decompress(&tokens, &output, &mut decoded);
}
