//! Contamination check: find benchmark items that also appear in a training corpus. Hash every run of
//! n consecutive words (n-gram) of the corpus into a set; score each benchmark item by the share of its
//! own n-grams found there; flag the items above a threshold; then compare the pass rate on flagged items
//! with the rate on the rest. A canary string, an unlikely marker published with the benchmark, is looked
//! for as well. The corpus is a handful of invented sentences, and whether an item was passed comes from a
//! lookup table that stands in for a model.

use algoviz::prelude::*;

const FNV_OFFSET: u32 = 2166136261;
const FNV_PRIME: u32 = 16777619;
// The columns of the benchmark table.
const NGRAMS: usize = 0;
const FOUND: usize = 1;
const SHARE: usize = 2;
const FLAGGED: usize = 3;
const PASSED: usize = 4;

/// The words of a text, separated by spaces.
fn split_words(text: &str) -> Vec<String> {
    let bytes = text.as_bytes();
    let mut words = Vec::new();
    let mut i = 0;
    while i < bytes.len() {
        if bytes[i] == b' ' {
            i += 1;
            continue;
        }
        let mut j = i;
        while j < bytes.len() && bytes[j] != b' ' {
            j += 1;
        }
        words.push(text[i..j].to_string());
        i = j;
    }
    words
}

/// Words first .. first + n - 1 with a space between each two: the n-gram as it is shown.
fn run_of_words(words: &[String], first: usize, n: usize) -> String {
    let mut shown = words[first].clone();
    for word in &words[first + 1..first + n] {
        shown += " ";
        shown += word;
    }
    shown
}

/// The 32-bit FNV-1a hash of words first .. first + n - 1 joined by spaces, less its top bit.
fn ngram_key(words: &[String], first: usize, n: usize) -> i64 {
    let mut h = FNV_OFFSET;
    for k in first..first + n {
        if k > first {
            h = (h ^ 32).wrapping_mul(FNV_PRIME); // the space between two words
        }
        for &ch in words[k].as_bytes() {
            h = (h ^ ch as u32).wrapping_mul(FNV_PRIME);
        }
    }
    (h & 0x7FFF_FFFF) as i64
}

/// The last four hexadecimal digits of a key, to show in the table.
fn short_form(key: i64) -> String {
    let digits = b"0123456789abcdef";
    let mut text = String::new();
    let mut shift = 12;
    while shift >= 0 {
        text.push(digits[((key >> shift) & 15) as usize] as char);
        shift -= 4;
    }
    text
}

/// Where the key is in its bucket, or None.
fn position(seen: &TracedBuckets, key: i64) -> Option<usize> {
    let bucket = key as usize % seen.count();
    (0..seen.size(bucket)).find(|&i| seen.peek_key(bucket, i) == key)
}

/// Put the hash of every n-gram of every document into the set. Return how many distinct ones.
fn index_corpus(corpus: &[String], n: usize, seen: &mut TracedBuckets, t: &Tracer) -> i64 {
    let mut stored = 0;
    for (d, document) in corpus.iter().enumerate() {
        t.set("reading", format!("corpus document {}", d + 1));
        let words = split_words(document);
        let mut first = 0;
        while first + n <= words.len() {
            let key = ngram_key(&words, first, n);
            if position(seen, key).is_none() {
                t.set("n-gram", run_of_words(&words, first, n));
                let bucket = key as usize % seen.count();
                seen.put_labelled(bucket, key, &short_form(key));
                stored += 1;
            }
            first += 1;
        }
    }
    stored
}

struct Overlap {
    total: i64, // the n-grams the item has
    found: i64, // how many of them are in the set
}

/// Slide a window of n words along the item and look each n-gram up.
fn overlap(text: &str, n: usize, seen: &TracedBuckets, t: &Tracer) -> Overlap {
    let words = split_words(text);
    let total = words.len() as i64 - n as i64 + 1;
    let mut found = 0;
    for first in 0..total.max(0) as usize {
        let key = ngram_key(&words, first, n);
        t.set("n-gram", run_of_words(&words, first, n));
        seen.probe(key as usize % seen.count());
        if let Some(i) = position(seen, key) {
            seen.key(key as usize % seen.count(), i);
            found += 1;
        }
    }
    Overlap { total: total.max(0), found }
}

/// The number of the first document that contains the canary string as a word, or 0.
fn find_canary(corpus: &[String], canary: &str) -> usize {
    for (d, document) in corpus.iter().enumerate() {
        if split_words(document).iter().any(|word| word == canary) {
            return d + 1;
        }
    }
    0
}

/// Score every item and flag those whose share of n-grams found is at least `threshold` percent.
fn check(
    items: &Json,
    (n, threshold): (usize, i64),
    seen: &TracedBuckets,
    table: &mut TracedGrid,
    t: &Tracer,
) -> Vec<bool> {
    let mut flagged = Vec::new();
    for i in 0..items.len() {
        t.set("reading", format!("benchmark item {}", i + 1));
        let o = overlap(items[i]["text"].as_str(), n, seen, t);
        table.set(i, NGRAMS, o.total);
        table.set(i, FOUND, o.found);
        let share = if o.total > 0 { 100 * o.found / o.total } else { 0 };
        table.set(i, SHARE, share);
        let flag = o.total > 0 && 100 * o.found >= threshold * o.total;
        if flag {
            table.set_text(i, FLAGGED, "flag");
            table.mark(i, FLAGGED, "target");
        }
        flagged.push(flag);
    }
    flagged
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("target", "Flagged: overlaps the corpus");
    t.legend("done", "Passed");
    t.legend("frontier", "The check got this item wrong");
    let n = input["n"].as_usize();
    let threshold = input["threshold"].as_i64();
    let corpus = input["corpus"].as_string_vec();
    let items = &input["items"];
    let count = items.len();
    t.set("n", n);
    let mut seen = t.buckets("corpus n-grams", input["buckets"].as_i64());
    let stored = index_corpus(&corpus, n, &mut seen, t);
    t.note(format!(
        "The corpus of {} documents has {stored} distinct runs of {n} words. Only their hashes are kept: four \
         digits of each are shown",
        corpus.len()
    ));
    let rows: Vec<String> = (0..count).map(|i| format!("item {}, {}", i + 1, items[i]["origin"].as_str())).collect();
    let mut table = t.table("benchmark", &rows, &["n-grams", "found", "share %", "flagged", "passed"]);
    let flagged = check(items, (n, threshold), &seen, &mut table, t);

    // The stand-in's results on the items the check flagged and on the ones it calls clean.
    let mut flagged_count = 0;
    let mut flagged_passed = 0;
    let mut clean_passed = 0;
    let mut missed = 0;
    let mut false_flags = 0;
    for i in 0..count {
        let passed = items[i]["passed"].as_i64() == 1;
        let flag = flagged[i];
        let is_new = items[i]["origin"].as_str() == "new";
        table.set_text(i, PASSED, if passed { "yes" } else { "no" });
        if passed {
            table.mark(i, PASSED, "done");
        }
        if flag {
            flagged_count += 1;
            flagged_passed += if passed { 1 } else { 0 };
        } else {
            clean_passed += if passed { 1 } else { 0 };
        }
        if flag && is_new {
            false_flags += 1;
            table.mark(i, FLAGGED, "frontier");
        }
        if !flag && !is_new {
            missed += 1;
            table.set_text(i, FLAGGED, "miss");
            table.mark(i, FLAGGED, "frontier");
        }
    }
    let clean_count = count as i64 - flagged_count;
    t.set("passed, flagged items", format!("{flagged_passed} of {flagged_count}"));
    t.set("passed, other items", format!("{clean_passed} of {clean_count}"));
    t.set("leaked items missed", missed);
    t.set("new items flagged", false_flags);
    let canary = input["canary"].as_str();
    if !canary.is_empty() {
        let document = find_canary(&corpus, canary);
        t.set(
            "canary string",
            if document > 0 { format!("in document {document}") } else { "not in the corpus".to_string() },
        );
        if document > 0 {
            t.note(format!(
                "The benchmark's canary string {canary} is in document {document}: the benchmark file itself was \
                 collected, whatever the overlap scores say"
            ));
        }
    }
    if flagged_count == 0 {
        t.note(format!(
            "No item shares {threshold}% of its {n}-word runs with the corpus. The stand-in passes {clean_passed} of \
             {clean_count} items"
        ));
    } else {
        t.note(format!(
            "Flagged items: the stand-in passes {flagged_passed} of {flagged_count}. Other items: {clean_passed} of \
             {clean_count}. The second figure is the one to report, as far as the check can be trusted"
        ));
    }
}
