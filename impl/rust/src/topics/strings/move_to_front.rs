//! Move-to-front coding: replace each character by its place in a list of symbols, then move it to the front.

use algoviz::prelude::*;

/// A linked list of the symbols in the given order. Returns its head.
fn symbol_list(alphabet: &[u8], symbols: &mut TracedNodes) -> Node {
    let head = symbols.create_labelled(alphabet[0], &(alphabet[0] as char).to_string());
    let mut last = head;
    for &ch in &alphabet[1..] {
        let node = symbols.create_labelled(ch, &(ch as char).to_string());
        symbols.set_next(last, node);
        last = node;
    }
    symbols.pointer("head", head);
    head
}

/// Unlink `node`, which follows `before`, and link it in at the front. Returns the new head.
fn to_front(symbols: &mut TracedNodes, head: Node, before: Option<Node>, node: Node) -> Node {
    let Some(before) = before else {
        return head; // it is the head already
    };
    let after = symbols.next(node);
    symbols.set_next(before, after);
    symbols.set_next(node, head);
    symbols.pointer("head", node);
    node
}

/// Write the place of each character in the list, which changes as it goes. Returns the list's final head.
///
/// The places are written as digits, so the list may hold at most ten symbols.
fn encode(source: &TracedText, symbols: &mut TracedNodes, mut head: Node, output: &mut TracedText) -> Node {
    for i in 0..source.size() {
        let ch = source.get(i);
        let mut before = None;
        let mut node = head;
        let mut index = 0;
        symbols.pointer("cur", node);
        while symbols.value(node) != ch as i64 {
            // walk down the list until the character is found
            before = Some(node);
            node = symbols.next(node).unwrap();
            index += 1;
            symbols.pointer("cur", node);
        }
        output.append(&index.to_string());
        head = to_front(symbols, head, before, node);
        source.mark(i, "done");
    }
    symbols.drop("cur");
    head
}

/// Undo the coding with a list that starts the same way and makes exactly the same moves.
fn decode(output: &TracedText, symbols: &mut TracedNodes, mut head: Node, decoded: &mut TracedText) -> String {
    for k in 0..output.size() {
        let index = output.get(k) as usize - '0' as usize;
        let mut before = None;
        let mut node = head;
        symbols.pointer("cur", node);
        for _ in 0..index {
            before = Some(node);
            node = symbols.next(node).unwrap();
            symbols.pointer("cur", node);
        }
        decoded.append(&(symbols.value(node) as u8 as char).to_string());
        head = to_front(symbols, head, before, node);
    }
    symbols.drop("cur");
    decoded.as_str().to_string()
}

/// Free every node of the list.
fn release(symbols: &mut TracedNodes, head: Node) {
    symbols.drop("head");
    let mut node = Some(head);
    while let Some(n) = node {
        let after = symbols.next(n);
        symbols.free(n);
        node = after;
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Encoded");
    let source = t.text("input", input["text"].as_str());
    let mut output = t.text("output", "");
    output.align(&source, 0);
    let mut alphabet = source.as_str().as_bytes().to_vec(); // a real coder starts with all 256 byte values
    alphabet.sort();
    alphabet.dedup();
    let mut symbols = t.nodes("symbols", "list");
    let first = symbol_list(&alphabet, &mut symbols);
    let head = encode(&source, &mut symbols, first, &mut output);
    let zeros = output.as_str().bytes().filter(|&c| c == b'0').count();
    t.note(format!("Zeros, each the same character as the one before: {zeros} of {}", output.size()));
    release(&mut symbols, head);
    t.note("The decoder starts from the same list as the encoder did");
    let mut decoded = t.text("decoded", "");
    let first = symbol_list(&alphabet, &mut symbols);
    decode(&output, &mut symbols, first, &mut decoded);
    t.note(format!("Making the same moves, the decoder got back {}", decoded.as_str()));
}
