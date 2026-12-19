//! Compressed posting lists: the sorted ids of the documents that contain a word, stored as the
//! gaps between them, and those gaps written with variable-byte or Elias-gamma codes. Two lists are
//! intersected by merging, or by galloping through the long one when the other is short. Last, the
//! first list is split into blocks of 2^b ids and each block stored the cheaper way, as a sorted
//! array of offsets or as a bitmap, as Roaring bitmaps do.

use algoviz::prelude::*;

// The rows of a posting list's table.
const ID: usize = 0;
const GAP: usize = 1;
const VBYTE: usize = 2;
const GAMMA: usize = 3;
// The first columns of the containers table; offsets or bitmap bits follow.
const KIND: usize = 0;
const BITS: usize = 1;
const WINDOW: i64 = 24; // the stream shows only its last bits, so that a long list stays readable

/// Variable-byte: seven bits of the number per byte, the eighth says whether another byte follows.
fn vbyte_bits(mut gap: i64) -> i64 {
    let mut size = 8;
    while gap >= 128 {
        gap /= 128;
        size += 8;
    }
    size
}

/// Elias gamma: the number in binary, after as many 0s as it has digits after the first.
fn gamma_code(mut gap: i64) -> String {
    let mut digits = String::new();
    while gap > 0 {
        digits.insert(0, (b'0' + (gap % 2) as u8) as char);
        gap /= 2;
    }
    "0".repeat(digits.len() - 1) + &digits
}

/// A table with the ids in its first row; the gaps and their code sizes are filled in by `encode`.
fn posting_table(word: &str, ids: &[i64], t: &Tracer) -> TracedGrid {
    let empty = Json::Array(vec![Json::Null; ids.len()]);
    let mut columns = Vec::new();
    for i in 0..ids.len() {
        columns.push(Json::from(i.to_string()));
    }
    let spec = Json::object(vec![
        ("values", Json::Array(vec![Json::from(ids), empty.clone(), empty.clone(), empty])),
        ("row_labels", Json::from(vec!["id", "gap", "vbyte bits", "gamma bits"])),
        ("col_labels", Json::Array(columns)),
    ]);
    t.grid(word, &spec)
}

/// Write each id as its gap from the one before, and size the gap in both codes.
fn encode(word: &str, table: &mut TracedGrid, stream: &mut TracedText, t: &Tracer) {
    stream.clear();
    let mut previous = 0;
    let mut vbyte = 0;
    let mut gamma = 0;
    for i in 0..table.cols() {
        let doc = table.get(ID, i);
        let gap = doc - previous;
        previous = doc;
        table.set(GAP, i, gap);
        table.set(VBYTE, i, vbyte_bits(gap));
        let code = gamma_code(gap);
        table.set(GAMMA, i, code.len());
        let size = stream.size() as i64;
        let overflow = size.min(size + code.len() as i64 - WINDOW);
        if overflow > 0 {
            stream.remove(0, overflow); // the oldest bits scroll off the front
        }
        stream.append(&code);
        vbyte += vbyte_bits(gap);
        gamma += code.len();
    }
    t.note(format!(
        "{}: {} ids take {} bits as 32-bit numbers, {} as variable bytes, {} in Elias gamma",
        word,
        table.cols(),
        32 * table.cols(),
        vbyte,
        gamma
    ));
}

/// Walk both lists together, always advancing the one with the smaller id.
fn merge(a: &TracedGrid, b: &TracedGrid, t: &Tracer) -> Vec<i64> {
    let mut found = Vec::new();
    let mut comparisons = 0;
    let mut i = 0;
    let mut j = 0;
    while i < a.cols() && j < b.cols() {
        let x = a.get(ID, i);
        let y = b.get(ID, j);
        comparisons += 1;
        t.set("comparisons", comparisons);
        if x == y {
            a.mark(ID, i, "target");
            b.mark(ID, j, "target");
            found.push(x);
            i += 1;
            j += 1;
        } else if x < y {
            i += 1;
        } else {
            j += 1;
        }
    }
    t.note(format!("Merging: {comparisons} comparisons, at most one per id of the two lists"));
    found
}

/// For each id of the short list, look ahead in the long one 1, 2, 4, 8 ... places, then binary search.
fn gallop(long_list: &TracedGrid, short_list: &TracedGrid, t: &Tracer) -> Vec<i64> {
    let mut found = Vec::new();
    let mut probes = 0;
    let mut lo: i64 = 0; // everything in the long list before lo is smaller than the ids still to find
    let n = long_list.cols() as i64;
    for j in 0..short_list.cols() {
        let y = short_list.get(ID, j);
        let mut below = lo - 1; // the last position known to hold an id smaller than y
        let mut step = 1;
        let mut high = n; // the first position known to hold an id of at least y, or n
        while lo + step - 1 < n {
            let probe = lo + step - 1;
            probes += 1;
            long_list.mark(ID, probe, "visited");
            if long_list.get(ID, probe) >= y {
                high = probe;
                break;
            }
            below = probe;
            step *= 2;
        }
        let mut left = below + 1;
        let mut right = high;
        while left < right {
            let middle = (left + right) / 2;
            probes += 1;
            long_list.mark(ID, middle, "visited");
            if long_list.get(ID, middle) >= y {
                right = middle;
            } else {
                left = middle + 1;
            }
        }
        t.set("probes", probes);
        if left < n && long_list.value(ID, left) == y {
            long_list.mark(ID, left, "target");
            found.push(y);
            lo = left + 1;
        } else {
            lo = left;
        }
    }
    t.note(format!("Galloping: {probes} probes of the long list"));
    found
}

/// Split the ids into blocks of 2^b and store each block as an array of offsets or as a bitmap.
fn containers(word: &str, table: &TracedGrid, block_bits: i64, t: &Tracer) {
    let size: i64 = 1 << block_bits;
    let mut columns = vec!["kind".to_string(), "bits".to_string()];
    for offset in 0..size {
        columns.push(offset.to_string());
    }
    let mut store = t.table(&format!("{word} containers"), NO_LABELS, &columns);
    let mut total = 0;
    let mut i = 0;
    while i < table.cols() {
        let block = table.value(ID, i) / size;
        let mut members = Vec::new();
        while i < table.cols() && table.value(ID, i) / size == block {
            members.push(table.value(ID, i) % size);
            i += 1;
        }
        let row = store.add_labelled_row(&format!("{}-{}", block * size, block * size + size - 1));
        // An array costs b bits per id, a bitmap one bit per possible id: take the smaller.
        let count = members.len() as i64;
        if count * block_bits <= size {
            store.set_text(row, KIND, "array");
            store.set(row, BITS, count * block_bits);
            for (k, &member) in members.iter().enumerate() {
                store.set(row, BITS + 1 + k, member);
            }
            total += count * block_bits;
        } else {
            store.set_text(row, KIND, "bitmap");
            store.set(row, BITS, size);
            for &offset in &members {
                store.set(row, BITS as i64 + 1 + offset, 1);
            }
            total += size;
        }
    }
    t.note(format!("{} containers hold the {} ids of {} in {} bits", store.rows(), table.cols(), word, total));
}

fn join(values: &[i64]) -> String {
    let mut out = String::new();
    for (i, value) in values.iter().enumerate() {
        out += &format!("{}{}", if i > 0 { ", " } else { "" }, value);
    }
    out
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("target", "In both");
    t.legend("visited", "Probed");
    let first = &input["lists"][0];
    let second = &input["lists"][1];
    let mut a = posting_table(first["word"].as_str(), &first["ids"].as_i64_vec(), t);
    let mut b = posting_table(second["word"].as_str(), &second["ids"].as_i64_vec(), t);
    let mut stream = t.text("gamma stream", "");
    encode(first["word"].as_str(), &mut a, &mut stream, t);
    encode(second["word"].as_str(), &mut b, &mut stream, t);
    let found = merge(&a, &b, t);
    let (long_list, short_list) = if a.cols() >= b.cols() { (&a, &b) } else { (&b, &a) };
    let again = gallop(long_list, short_list, t);
    if again != found {
        panic!("galloping and merging disagree");
    }
    t.set("in both", if found.is_empty() { "none".to_string() } else { join(&found) });
    containers(first["word"].as_str(), &a, input["block_bits"].as_i64(), t);
}
