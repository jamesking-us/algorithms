//! Piece table: a document kept as a list of pieces, each a span of one of two buffers. The original
//! text is never changed and typed text is only ever appended to the add buffer, so an edit changes
//! the list of pieces and never moves the text.

use algoviz::prelude::*;

const ORIGINAL: usize = 0;
const ADD: usize = 1;

/// The document is the pieces read in order. A piece says which buffer, where in it, and how long.
///
/// Each piece is a node in a linked list; its value is its length, and it shows the text it stands for.
struct PieceTable {
    buffers: [TracedText; 2], // the original, never changed, and the add buffer, only ever appended to
    list: TracedNodes,
    buffer_of: Vec<usize>, // buffer_of[node id]: which buffer the piece is a span of
    start_of: Vec<i64>,    // start_of[node id]: where in that buffer it starts
    head: Option<Node>,
    shown: Option<usize>, // the buffer in which a piece's span is highlighted
}

impl PieceTable {
    fn new(t: &Tracer, text: &str) -> PieceTable {
        let mut table = PieceTable {
            buffers: [t.text("original", text), t.text("add buffer", "")],
            list: t.nodes("pieces", "list"),
            buffer_of: Vec::new(),
            start_of: Vec::new(),
            head: None,
            shown: None,
        };
        if !text.is_empty() {
            table.head = Some(table.piece(ORIGINAL, 0, text.len() as i64));
        }
        table.list.pointer("head", table.head);
        table
    }

    /// Insert text before character `position`: append it to the add buffer and link in one new piece.
    fn insert(&mut self, position: i64, text: &str) {
        let (before, after) = self.split_at(position);
        let start = self.buffers[ADD].size() as i64;
        self.buffers[ADD].append(text);
        let node = self.piece(ADD, start, text.len() as i64);
        self.list.set_next(node, after);
        self.link(before, Some(node));
    }

    /// Delete `count` characters from `position`: cut at both ends and unlink the pieces between.
    fn remove(&mut self, position: i64, count: i64) {
        let last = self.split_at(position + count).1;
        let (before, mut node) = self.split_at(position);
        self.link(before, last);
        while node != last {
            let n = node.unwrap();
            let following = self.list.next(n);
            self.list.free(n);
            node = following;
        }
    }

    /// The document, untraced: the pieces' text in order.
    fn to_text(&self) -> String {
        let mut text = String::new();
        let mut node = self.head;
        while let Some(n) = node {
            let start = self.start_of[n.id()] as usize;
            let length = self.list.peek(n) as usize;
            text += &self.buffers[self.buffer_of[n.id()]].as_str()[start..start + length];
            node = self.list.next(n);
        }
        text
    }

    /// A new piece: `length` characters of a buffer from `start`.
    fn piece(&mut self, which: usize, start: i64, length: i64) -> Node {
        let node = self.list.create(length); // drawn as its length: a span of text does not fit a node
        self.buffer_of.push(which);
        self.start_of.push(start);
        let name = if which == ORIGINAL { "orig " } else { "add " };
        self.list.note(node, format!("{name}{start}"));
        node
    }

    /// Highlight in its buffer the span a piece stands for, or no span if `node` is `None`.
    fn show_span(&mut self, node: Option<Node>) {
        let which = node.map(|n| self.buffer_of[n.id()]);
        if let Some(shown) = self.shown.filter(|&shown| Some(shown) != which) {
            self.buffers[shown].range("piece", 0, -1);
        }
        if let (Some(n), Some(which)) = (node, which) {
            let start = self.start_of[n.id()];
            self.buffers[which].range("piece", start, start + self.list.peek(n) - 1);
        }
        self.shown = which;
    }

    /// Make a piece boundary at `position` and return the pieces either side of it.
    ///
    /// Walk the list, skipping whole pieces. If the position falls inside a piece, replace that
    /// piece by two: the characters before the position and those from it on.
    fn split_at(&mut self, mut position: i64) -> (Option<Node>, Option<Node>) {
        let mut before: Option<Node> = None;
        let mut node = self.head;
        while let Some(n) = node {
            self.list.pointer("cur", n);
            self.show_span(Some(n));
            let length = self.list.value(n);
            if position < length {
                break;
            }
            position -= length; // the whole piece comes before the position
            before = Some(n);
            node = self.list.next(n);
        }
        self.list.drop("cur");
        self.show_span(None);
        let Some(n) = node else {
            return (before, node);
        };
        if position == 0 {
            return (before, node);
        }
        // The position is inside this piece: split it in two.
        let which = self.buffer_of[n.id()];
        let start = self.start_of[n.id()];
        let left = self.piece(which, start, position);
        let right = self.piece(which, start + position, self.list.peek(n) - position);
        self.list.set_next(left, right);
        let after = self.list.next(n);
        self.list.set_next(right, after);
        self.link(before, Some(left));
        self.list.free(n);
        (Some(left), Some(right))
    }

    /// Make `node` follow `before`, or be the first piece if `before` is `None`.
    fn link(&mut self, before: Option<Node>, node: Option<Node>) {
        match before {
            None => {
                self.head = node;
                self.list.pointer("head", node);
            }
            Some(before) => self.list.set_next(before, node),
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut table = PieceTable::new(t, input["text"].as_str());
    t.set("document", table.to_text());
    for operation in input["operations"].as_array() {
        let position = operation[1].as_i64();
        if operation[0].as_str() == "insert" {
            let text = operation[2].as_str();
            t.note(format!("Insert \"{text}\" before character {position}"));
            table.insert(position, text);
        } else {
            let count = operation[2].as_i64();
            t.note(format!("Delete {count} characters from character {position}"));
            table.remove(position, count);
        }
        t.set("document", table.to_text());
    }
}
