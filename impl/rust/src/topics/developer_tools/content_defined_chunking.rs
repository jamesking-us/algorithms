//! Content-defined chunking: cut a stream of bytes into chunks where the content says so, not every
//! so many bytes. A rolling hash of the last few bytes is kept as the scan moves along, and a chunk ends
//! wherever the low bits of that hash are all zero, subject to a smallest and a largest chunk size. Chunks
//! are stored under their hash, so a chunk seen before costs nothing. Insert one byte into the data and
//! fixed-size chunks all shift and change; content-defined cuts stay where the bytes that caused them are,
//! and only the chunk around the edit is new.

use algoviz::prelude::*;

const BASE: i64 = 31; // the rolling hash treats the window as a number written in this base
const MODULUS: i64 = 65521; // and keeps it below this prime

fn length(text: &str) -> i64 {
    text.len() as i64
}

fn count(chunks: &[String]) -> i64 {
    chunks.len() as i64
}

fn byte_at(data: &str, i: i64) -> i64 {
    data.as_bytes()[i as usize] as i64
}

/// 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits.
fn fnv1a(text: &str) -> u32 {
    let mut h: u32 = 2166136261;
    for &ch in text.as_bytes() {
        h ^= ch as u32;
        h = h.wrapping_mul(16777619); // unsigned arithmetic keeps the low 32 bits
    }
    h
}

/// A 32-bit hash folded to 16 bits by xoring its halves, as four hexadecimal digits.
fn hex4(h: u32) -> String {
    let folded = (h >> 16) ^ (h % 65536);
    let digits = b"0123456789abcdef";
    let mut out = String::new();
    let mut shift = 12;
    while shift >= 0 {
        out.push(digits[((folded >> shift) % 16) as usize] as char);
        shift -= 4;
    }
    out
}

/// End a chunk: data[start:end]. On the strip a bar goes in after it; the strip already holds one bar for
/// every earlier chunk.
fn cut(strip: &mut TracedText, chunks: &mut Vec<String>, data: &str, start: i64, end: i64) {
    strip.insert(end + count(chunks), "|");
    chunks.push(data[start as usize..end as usize].to_string());
}

/// Cut every `size` bytes.
fn fixed_size(data: &str, size: i64, strip: &mut TracedText) -> Vec<String> {
    let mut chunks = Vec::new();
    let mut start = 0;
    while start < length(data) {
        let end = (start + size).min(length(data));
        cut(strip, &mut chunks, data, start, end);
        start = end;
    }
    chunks
}

/// How content-defined chunking cuts.
struct Rule {
    window: i64,
    mask: i64,
    smallest: i64,
    largest: i64,
}

/// Cut after each byte at which the hash of the last `window` bytes has no bit of `mask` set, but never
/// before a chunk has `smallest` bytes, and always when it has `largest`.
fn content_defined(data: &str, rule: &Rule, strip: &mut TracedText, t: &Tracer) -> Vec<String> {
    let Rule { window, mask, smallest, largest } = *rule;
    let mut chunks = Vec::new();
    let mut top = 1; // BASE to the power window - 1: the weight of the byte that leaves the window
    for _ in 0..window - 1 {
        top = (top * BASE) % MODULUS;
    }
    let mut h = 0;
    let mut start = 0;
    for i in 0..length(data) {
        if i >= window {
            // the oldest byte leaves the window
            h = (h + MODULUS - (byte_at(data, i - window) * top) % MODULUS) % MODULUS;
        }
        h = (h * BASE + byte_at(data, i)) % MODULUS; // the new byte enters
        strip.range("window", (i - window + 1).max(start) + count(&chunks), i + count(&chunks));
        t.set("window hash", h);
        let size = i + 1 - start;
        if size >= largest || (size >= smallest && (h & mask) == 0) || i + 1 == length(data) {
            cut(strip, &mut chunks, data, start, i + 1);
            start = i + 1;
        }
    }
    strip.range("window", 0, -1);
    chunks
}

/// Look each chunk up in the store by its hash. Return how many bytes are in chunks the store does not
/// have, which is what a backup or a transfer of the new version costs.
fn store_again(chunks: &[String], stored: &[u32], strip: &TracedText, t: &Tracer) -> i64 {
    let mut new_bytes = 0;
    let mut at = 0; // where the chunk starts on the strip
    for chunk in chunks {
        let h = fnv1a(chunk);
        t.set("chunk", chunk.as_str());
        t.set("chunk hash", hex4(h));
        let known = stored.contains(&h);
        if !known {
            new_bytes += length(chunk);
        }
        for k in 0..length(chunk) {
            strip.mark(at + k, if known { "done" } else { "target" });
        }
        at += length(chunk) + 1;
    }
    new_bytes
}

fn new_chunks(chunks: &[String], stored: &[u32]) -> i64 {
    let mut fresh = 0;
    for chunk in chunks {
        if !stored.contains(&fnv1a(chunk)) {
            fresh += 1;
        }
    }
    fresh
}

fn hashes(chunks: &[String]) -> Vec<u32> {
    chunks.iter().map(|chunk| fnv1a(chunk)).collect()
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Chunk already stored");
    t.legend("target", "New chunk: has to be stored");
    let before = input["before"].as_str();
    let after = input["after"].as_str();
    let size = input["fixed_size"].as_i64();
    let rule = Rule {
        window: input["window"].as_i64(),
        mask: input["mask"].as_i64(),
        smallest: input["min_size"].as_i64(),
        largest: input["max_size"].as_i64(),
    };
    let largest = rule.largest;
    let edited = !after.is_empty();
    let mut fixed_before = t.text("fixed, before", before);
    let mut fixed_after = if edited { Some(t.text("fixed, after", after)) } else { None };
    let mut content_before = t.text("content, before", before);
    let mut content_after = if edited { Some(t.text("content, after", after)) } else { None };

    let mut chunks = fixed_size(before, size, &mut fixed_before);
    t.set("fixed-size chunks", count(&chunks));
    let mut fixed_cost = 0;
    if let Some(fixed_after) = fixed_after.as_mut() {
        let stored = hashes(&chunks);
        let again = fixed_size(after, size, fixed_after);
        fixed_cost = store_again(&again, &stored, fixed_after, t);
        let fixed_new = new_chunks(&again, &stored);
        t.note(format!(
            "Cut every {size} bytes, the store lacks {fixed_new} of the {} chunks of the new version: {fixed_cost} of \
             its {} bytes have to be stored again",
            count(&again),
            length(after)
        ));
    }

    chunks = content_defined(before, &rule, &mut content_before, t);
    t.set("content-defined chunks", count(&chunks));
    let Some(content_after) = content_after.as_mut() else {
        let mut forced = 0;
        let mut shortest = length(before); // no chunk is longer than the data, and with no data both are 0
        let mut longest = 0;
        for chunk in &chunks {
            if length(chunk) == largest {
                forced += 1;
            }
            shortest = shortest.min(length(chunk));
            longest = longest.max(length(chunk));
        }
        t.note(format!(
            "The same {} bytes cut where the data says so: {} chunks, between {shortest} and {longest} bytes long. \
             Chunks cut only because they reached the largest size allowed, {largest}: {forced}",
            length(before),
            count(&chunks)
        ));
        return;
    };
    let stored = hashes(&chunks);
    let again = content_defined(after, &rule, content_after, t);
    let cost = store_again(&again, &stored, content_after, t);
    let fresh = new_chunks(&again, &stored);
    t.note(format!(
        "Cut by content, the store lacks {fresh} of the {} chunks: {cost} of {} bytes have to be stored again, \
         against {fixed_cost} with fixed-size chunks",
        count(&again),
        length(after)
    ));
}
