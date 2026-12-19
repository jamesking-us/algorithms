// Operational transformation: two clients edit copies of one text at the same time and a server
// puts their operations in one order. An operation says where it acts: insert a character at a position,
// or delete the character at a position. A position is only right for the text the operation was made on,
// so before an operation is applied to a copy that has already taken a concurrent one, it is transformed
// against it: shifted right past an insertion before it, left past a deletion before it. Both sides
// transform, and all copies end with the same text.
use algoviz::prelude::*;

const SERVER: usize = 0; // the columns of the table: where an operation acts at the server,
const OTHER: usize = 1; // and at the other client

#[derive(Clone)]
struct Op {
    kind: String, // "insert", "delete", or "nothing" once there is nothing left to do
    position: i64,
    letter: String,
    site: i64, // the client that made it: 0 for A, 1 for B
}

impl Op {
    fn at(&self, place: i64) -> Op {
        Op { kind: self.kind.clone(), position: place, letter: self.letter.clone(), site: self.site }
    }

    fn describe(&self) -> String {
        if self.kind == "insert" {
            return format!("insert {} at {}", self.letter, self.position);
        }
        format!("delete at {}", self.position)
    }
}

// Both operations were made on the same text. Return `op` as it has to be applied to a copy on which
// `against` has already been applied.
fn transform(op: &Op, against: &Op) -> Op {
    if op.kind == "nothing" || against.kind == "nothing" {
        return op.clone();
    }
    if against.kind == "insert" {
        if op.position < against.position {
            return op.clone();
        }
        if op.kind == "insert" && op.position == against.position && op.site < against.site {
            return op.clone(); // two insertions at one place: the lower client goes first, on every copy
        }
        return op.at(op.position + 1);
    }
    if op.position < against.position || (op.kind == "insert" && op.position == against.position) {
        return op.clone();
    }
    if op.position > against.position {
        return op.at(op.position - 1);
    }
    Op { kind: "nothing".to_string(), position: op.position, letter: String::new(), site: op.site } // both deleted the same character
}

// Carry out an operation on a copy of the text. A position past the end, which only an untransformed
// operation can have, is treated as the end.
fn apply(copy: &mut TracedText, op: &Op, state: &str) {
    if op.kind == "insert" {
        let position = op.position.min(copy.size() as i64);
        copy.insert(position, &op.letter);
        copy.mark(position, state);
    } else if op.kind == "delete" && op.position < copy.size() as i64 {
        copy.remove(op.position, 1);
    }
}

// Write into the table where an operation acted on another copy.
fn show(table: &mut TracedGrid, row: usize, column: usize, made: &Op, applied: &Op) {
    if applied.kind == "nothing" {
        table.set_text(row, column, "none");
        table.mark(row, column, "frontier");
        return;
    }
    table.set(row, column, applied.position);
    if applied.position != made.position {
        table.mark(row, column, "frontier");
    }
}

/// The three copies of the text and the table, as `edit_together` uses them.
struct Copies {
    client_a: TracedText,
    server: TracedText,
    client_b: TracedText,
    table: TracedGrid,
}

// One round: A and B each make an operation on the same text without knowing of the other's. The server
// takes A's first.
fn edit_together(a: &Op, b: &Op, copies: &mut Copies, transforming: bool, t: &Tracer) {
    let Copies { client_a, server, client_b, table } = copies;
    t.set("phase", "both clients edit");
    let row_a = table.add_labelled_row(&format!("A: {}", a.describe()));
    apply(client_a, a, "done");
    let row_b = table.add_labelled_row(&format!("B: {}", b.describe()));
    apply(client_b, b, "done");

    t.set("phase", "the server orders them");
    apply(server, a, "path");
    show(table, row_a, SERVER, a, a);
    let b_after_a = if transforming { transform(b, a) } else { b.clone() }; // B did not know of a when it made b
    apply(server, &b_after_a, "path");
    show(table, row_b, SERVER, b, &b_after_a);

    t.set("phase", "the clients catch up");
    apply(client_a, &b_after_a, "path"); // A is where the server was when it applied b
    show(table, row_b, OTHER, b, &b_after_a);
    let a_after_b = if transforming { transform(a, b) } else { a.clone() }; // B has applied its own b already
    apply(client_b, &a_after_b, "path");
    show(table, row_a, OTHER, a, &a_after_b);
}

fn read(step: &Json, site: i64) -> Op {
    let kind = step["do"].as_str().to_string();
    let letter = if kind == "insert" { step["char"].as_str().to_string() } else { String::new() };
    Op { kind, position: step["at"].as_i64(), letter, site }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Typed on this copy");
    t.legend("path", "Arrived from elsewhere");
    t.legend("frontier", "Changed by transformation");
    let client_a = t.text("client A", input["text"].as_str());
    let server = t.text("server", input["text"].as_str());
    let client_b = t.text("client B", input["text"].as_str());
    let table = t.table("where each operation acts", NO_LABELS, &["at the server", "at the other client"]);
    let mut copies = Copies { client_a, server, client_b, table };
    let transforming = input["transform"].as_bool();
    for step in input["rounds"].as_array() {
        edit_together(&read(&step["A"], 0), &read(&step["B"], 1), &mut copies, transforming, t);
        if copies.client_a.as_str() != copies.client_b.as_str() {
            break;
        }
    }
    let a = copies.client_a.as_str().to_string();
    let b = copies.client_b.as_str().to_string();
    let server = copies.server.as_str().to_string();
    if a != b || a != server {
        t.note(format!(
            "The copies have diverged: A reads {a}, the server reads {server} and B reads {b}. A position made on one text was used on another"
        ));
    } else if transforming {
        t.note(format!(
            "All three copies read {a}. On each copy, an operation that arrived from elsewhere was first adjusted for what that copy had already taken"
        ));
    } else {
        t.note(format!(
            "All three copies read {a}, with nothing transformed: this time the operations happened to give the same text in either order"
        ));
    }
}
