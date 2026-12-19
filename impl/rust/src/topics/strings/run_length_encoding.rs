//! Run-length encoding: write each run of a repeated character as its length followed by the character.

use algoviz::prelude::*;

/// Replace every run of equal characters with its length in decimal and the character.
///
/// The text must not contain digits, or the decoder could not tell a count from a character.
fn encode(source: &TracedText, encoded: &mut TracedText) -> String {
    let n = source.size();
    let mut start = 0; // where the current run begins
    while start < n {
        let ch = source.get(start);
        let mut length = 1;
        while start + length < n && source.equal(start + length, source, start) {
            length += 1;
        }
        source.range("run", start, start + length - 1);
        encoded.append(&format!("{length}{ch}"));
        for i in start..start + length {
            source.mark(i, "done");
        }
        start += length;
    }
    if n > 0 {
        source.range("run", 0, -1);
    }
    encoded.as_str().to_string()
}

/// Read a count, digit by digit, then the character it applies to, and write the run out again.
fn decode(encoded: &TracedText, decoded: &mut TracedText, t: &Tracer) -> String {
    let mut count = 0;
    let mut token = 0; // where the current count begins
    for k in 0..encoded.size() {
        let ch = encoded.get(k);
        if ch.is_ascii_digit() {
            count = count * 10 + (ch as usize - '0' as usize);
            t.set("count", count);
        } else {
            encoded.range("token", token, k);
            decoded.append(&ch.to_string().repeat(count));
            count = 0;
            token = k + 1;
        }
    }
    if encoded.size() > 0 {
        encoded.range("token", 0, -1);
    }
    decoded.as_str().to_string()
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Encoded");
    let source = t.text("input", input["text"].as_str());
    let mut encoded = t.text("encoded", "");
    encode(&source, &mut encoded);
    let mut decoded = t.text("decoded", "");
    decode(&encoded, &mut decoded, t);
    t.set("count", Json::Null);
    t.note(format!("{} characters became {}", source.size(), encoded.size()));
}
