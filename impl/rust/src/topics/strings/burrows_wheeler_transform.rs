//! Burrows-Wheeler transform: sort the rotations of a text and keep the last column; undo it with the LF mapping.

use algoviz::prelude::*;

const SENTINEL: char = '$'; // ends the text; sorts before every letter and occurs nowhere else
const COUNT: usize = 0; // the rows of the table of counts
const NEXT: usize = 1;

/// Does the rotation that starts at a sort before the one that starts at b?
///
/// The two are compared character by character, wrapping around the end of the text.
/// The sentinel occurs once, so two different rotations always differ somewhere.
fn rotation_less(text: &TracedText, a: usize, b: usize) -> bool {
    let n = text.size();
    for k in 0..n {
        if !text.equal((a + k) % n, text, (b + k) % n) {
            return text.peek((a + k) % n) < text.peek((b + k) % n);
        }
    }
    false
}

fn numbers(n: usize) -> Vec<String> {
    (0..n).map(|j| j.to_string()).collect()
}

/// The start of every rotation, in sorted order of the rotations: an insertion sort.
fn sort_rotations(text: &TracedText, t: &Tracer) -> TracedGrid {
    let n = text.size();
    let mut order = t.table("order", &["start"], &numbers(n));
    for j in 0..n {
        order.set(0, j, j);
    }
    for i in 1..n as i64 {
        let start = order.get(0, i);
        let mut j = i - 1;
        while j >= 0 {
            let other = order.get(0, j);
            if !rotation_less(text, start as usize, other as usize) {
                break;
            }
            order.set(0, j + 1, other); // the larger rotation moves one place right
            j -= 1;
        }
        order.set(0, j + 1, start);
    }
    order
}

/// Write out the sorted rotations, one row each, and read their last characters.
fn transform(text: &TracedText, order: &TracedGrid, t: &Tracer) -> TracedText {
    let n = text.size();
    let s = text.as_str();
    let mut rows = Vec::new();
    for j in 0..n {
        let start = order.get(0, j) as usize;
        let row = t.text(&format!("row {j}"), format!("{}{}", &s[start..], &s[..start]));
        row.align(text, 0);
        rows.push(row);
    }
    let mut last = t.text("last", "");
    for row in &rows {
        let ch = row.get(n - 1);
        row.mark(n - 1, "done");
        last.append(&ch.to_string());
    }
    last
}

/// LF[j] is the row whose rotation is row j's rotation turned one step right.
///
/// That rotation starts with row j's last character. Rows that start with the same
/// character keep the order of the rows they come from, so LF[j] is where that
/// character's block of rows starts, plus the number of the same character above
/// row j in the last column: a counting sort of the last column.
fn lf_mapping(last: &TracedText, t: &Tracer) -> TracedGrid {
    let n = last.size();
    let mut alphabet: Vec<char> = last.as_str().chars().collect();
    alphabet.sort();
    alphabet.dedup();
    let labels: Vec<String> = alphabet.iter().map(|ch| ch.to_string()).collect();
    let mut counts = t.table("counts", &["count", "next"], &labels);
    let column_of = |ch: char| alphabet.iter().position(|&c| c == ch).unwrap();
    for j in 0..n {
        let column = column_of(last.get(j));
        let count = counts.value(COUNT, column) + 1;
        counts.set(COUNT, column, count);
    }
    let mut above = 0; // rows that start with a smaller character
    for column in 0..alphabet.len() {
        counts.set(NEXT, column, above);
        above += counts.get(COUNT, column);
    }
    let mut lf = t.table("lf", &["LF"], &numbers(n));
    for j in 0..n {
        let column = column_of(last.get(j));
        let row = counts.get(NEXT, column);
        lf.set(0, j, row);
        counts.set(NEXT, column, row + 1);
    }
    lf
}

/// The characters of a list, untraced.
fn spelled(nodes: &TracedNodes, head: Option<Node>) -> String {
    let mut out = String::new();
    let mut node = head;
    while let Some(n) = node {
        out.push(nodes.peek(n) as u8 as char);
        node = nodes.next(n);
    }
    out
}

/// Rebuild the text from its last character backwards.
///
/// Row 0 starts with the sentinel, so its last character is the last letter of the text.
/// LF leads to the row that starts with that letter, whose last character comes before it.
fn inverse(last: &TracedText, lf: &TracedGrid, t: &Tracer) -> String {
    let n = last.size();
    let mut decoded = t.nodes("decoded", "list");
    let mut head: Option<Node> = None;
    let mut row = 0;
    for _ in 0..n - 1 {
        last.pointer("row", row);
        let ch = last.get(row);
        let node = decoded.create_labelled(ch as i64, &ch.to_string());
        if let Some(h) = head {
            decoded.set_next(node, h); // each character goes in front of those after it
        }
        head = Some(node);
        row = lf.get(0, row);
    }
    last.pointer("row", -1);
    spelled(&decoded, head)
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Last column");
    let mut text = t.text("text", input["text"].as_str());
    text.append(&SENTINEL.to_string());
    let order = sort_rotations(&text, t);
    let last = transform(&text, &order, t);
    t.note(format!("The transform is {}: only this is stored", last.as_str()));
    let lf = lf_mapping(&last, t);
    let decoded = inverse(&last, &lf, t);
    t.note(format!("Following LF from row 0 spelled the text from its end: {decoded}"));
}
