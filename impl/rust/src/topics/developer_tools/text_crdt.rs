//! Text CRDT (a replicated growable array): several replicas of one text are edited at the same time,
//! with no lock and no server deciding the order. Every character has an identity that never changes, made
//! of a counter and the replica that typed it. An insertion names the character it goes after, and a
//! deletion names the character it removes, which stays in the list as a tombstone so that later operations
//! can still refer to it. Replicas apply each other's operations in whatever order they arrive and end with
//! the same text.

use algoviz::prelude::*;

const SITES: i64 = 4; // an identity is counter * SITES + site, so identities compare by counter, then by site
const SITE_NAMES: &[u8] = b"sAB"; // site 0 wrote the starting text, sites 1 and 2 are the replicas A and B
const START: i64 = 0; // the identity of the marker before the first character

fn site_name(site: i64) -> char {
    SITE_NAMES[site as usize] as char
}

/// An identity as it is shown: the site and the counter, such as A5.
fn id_name(identity: i64) -> String {
    format!("{}{}", site_name(identity % SITES), identity / SITES)
}

#[derive(Clone)]
struct Operation {
    insert: bool,   // an insertion or a deletion
    identity: i64,  // of the new character (0 for a deletion)
    reference: i64, // the character to insert after, or the character to delete
    letter: u8,
    number: usize, // its row in the table of operations, once it has one
}

impl Operation {
    fn describe(&self) -> String {
        if self.insert {
            return format!(
                "{}: put {} after {}",
                id_name(self.identity),
                self.letter as char,
                id_name(self.reference)
            );
        }
        format!("delete {}", id_name(self.reference))
    }
}

struct Replica {
    site: i64,
    clock: i64,    // the largest counter this replica has seen
    ids: Vec<i64>, // the identity of every element, in text order; element 0 is the start marker
    chars: Vec<u8>,
    deleted: Vec<bool>,
    waiting: Vec<Operation>, // operations that arrived before the character they refer to
    nodes: TracedNodes,
    picture: Vec<Node>,
}

impl Replica {
    fn new(site: i64, start: &str, t: &Tracer) -> Replica {
        let mut nodes = t.nodes(&format!("replica {}", site_name(site)), "list");
        let first = nodes.create_labelled(0, "^");
        let mut replica = Replica {
            site,
            clock: start.len() as i64,
            ids: vec![START],
            chars: vec![b'^'],
            deleted: vec![false],
            waiting: Vec::new(),
            nodes,
            picture: vec![first],
        };
        for (k, &ch) in start.as_bytes().iter().enumerate() {
            replica.place(k + 1, (k as i64 + 1) * SITES, ch);
        }
        replica
    }

    /// What a reader of this replica sees: the characters that are not deleted.
    fn text(&self) -> String {
        let mut out = String::new();
        for k in 1..self.ids.len() {
            if !self.deleted[k] {
                out.push(self.chars[k] as char);
            }
        }
        out
    }

    /// The user of this replica types a character after visible character `position` (0: at the start).
    fn type_char(&mut self, position: i64, letter: u8) -> Operation {
        self.clock += 1;
        let operation = Operation {
            insert: true,
            identity: self.clock * SITES + self.site,
            reference: self.ids[self.visible(position)],
            letter,
            number: 0,
        };
        self.apply(&operation);
        operation
    }

    /// The user of this replica deletes visible character number `position`, counting from 1.
    fn erase(&mut self, position: i64) -> Operation {
        let operation = Operation {
            insert: false,
            identity: 0,
            reference: self.ids[self.visible(position)],
            letter: b' ',
            number: 0,
        };
        self.apply(&operation);
        operation
    }

    /// Take an operation from the network. Return the operations that could now be applied: this one and
    /// any that were waiting for it, or none if it has to wait itself.
    fn receive(&mut self, operation: &Operation) -> Vec<Operation> {
        if !self.apply(operation) {
            self.waiting.push(operation.clone());
            return Vec::new();
        }
        let mut applied = vec![operation.clone()];
        let mut progress = true;
        while progress {
            progress = false;
            for k in 0..self.waiting.len() {
                let waiting = self.waiting[k].clone();
                if self.apply(&waiting) {
                    applied.push(waiting);
                    self.waiting.remove(k);
                    progress = true;
                    break;
                }
            }
        }
        applied
    }

    /// Where the element with this identity is, or None if it has not arrived here.
    fn find(&self, identity: i64) -> Option<usize> {
        self.ids.iter().position(|&id| id == identity)
    }

    /// The element that is visible character number `position`, counting from 1; 0 is the start marker.
    fn visible(&self, position: i64) -> usize {
        let mut k = 0;
        let mut seen = 0;
        while seen < position {
            k += 1;
            if !self.deleted[k] {
                seen += 1;
            }
        }
        k
    }

    /// Put a new element at index `at` of the list.
    fn place(&mut self, at: usize, identity: i64, letter: u8) {
        let node = self.nodes.create_labelled(identity / SITES, &(letter as char).to_string());
        self.nodes.note(node, id_name(identity));
        if at < self.picture.len() {
            self.nodes.set_next(node, self.picture[at]);
        }
        self.nodes.set_next(self.picture[at - 1], node);
        self.ids.insert(at, identity);
        self.chars.insert(at, letter);
        self.deleted.insert(at, false);
        self.picture.insert(at, node);
    }

    /// Apply an operation, local or from another replica. Return false, changing nothing, if the
    /// character it refers to has not arrived here yet.
    fn apply(&mut self, operation: &Operation) -> bool {
        let Some(mut at) = self.find(operation.reference) else {
            return false;
        };
        if !operation.insert {
            self.deleted[at] = true;
            self.nodes.mark(self.picture[at], "rejected"); // a tombstone: hidden from readers, kept as an anchor
            return true;
        }
        self.clock = self.clock.max(operation.identity / SITES);
        at += 1;
        // Others may have inserted after the same character. The larger identity goes first, on every
        // replica, so skip the elements here that outrank the new one.
        while at < self.ids.len() && self.ids[at] > operation.identity {
            at += 1;
        }
        self.place(at, operation.identity, operation.letter);
        self.nodes.mark(self.picture[at], "done");
        true
    }
}

/// Two replicas, the operations they have made, and a table of where each operation has got to.
struct Session {
    t: Tracer,
    replicas: Vec<Replica>,
    operations: Vec<Operation>,
    delivered: Vec<[bool; 2]>, // for each operation, whether each replica has been sent it
    table: TracedGrid,
}

impl Session {
    fn new(start: &str, t: &Tracer) -> Session {
        let replicas = vec![Replica::new(1, start, t), Replica::new(2, start, t)];
        let table = t.table("operations", NO_LABELS, &["at A", "at B"]);
        let session = Session { t: t.clone(), replicas, operations: Vec::new(), delivered: Vec::new(), table };
        session.show_text();
        session
    }

    /// Record an operation that replica `by` has just made and applied to itself.
    fn made(&mut self, mut operation: Operation, by: usize) {
        let row = self.table.add_labelled_row(&operation.describe());
        operation.number = row;
        self.operations.push(operation);
        self.delivered.push([by == 0, by == 1]);
        self.table.set_text(row, by, "made");
        self.table.mark(row, by, "done");
        self.table.set_text(row, 1 - by, "...");
        self.table.mark(row, 1 - by, "frontier");
        self.show_text();
    }

    /// The network hands operation `number` to replica `to`.
    fn deliver(&mut self, number: usize, to: usize) {
        if self.delivered[number][to] {
            return;
        }
        self.delivered[number][to] = true;
        let operation = self.operations[number].clone();
        let applied = self.replicas[to].receive(&operation);
        if applied.is_empty() {
            self.table.set_text(number, to, "wait");
            self.table.mark(number, to, "visited");
            self.t.note(format!(
                "Replica {} has not yet seen {}, which this operation refers to: it is set aside until that character \
                 arrives",
                site_name(to as i64 + 1),
                id_name(operation.reference)
            ));
        }
        for operation in &applied {
            self.table.set_text(operation.number, to, "ok");
            self.table.mark(operation.number, to, "done");
        }
        self.show_text();
    }

    fn show_text(&self) {
        for replica in &self.replicas {
            self.t.set(format!("{} reads", site_name(replica.site)), replica.text());
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("rejected", "Deleted: a tombstone");
    t.legend("done", "Applied");
    t.legend("frontier", "On its way");
    t.legend("visited", "Waiting for its anchor");
    let mut session = Session::new(input["start"].as_str(), t);
    for step in input["steps"].as_array() {
        let action = step["do"].as_str();
        if action == "deliver" {
            session.deliver(step["operation"].as_usize() - 1, if step["to"].as_str() == "A" { 0 } else { 1 });
            continue;
        }
        let by = if step["at"].as_str() == "A" { 0 } else { 1 };
        let position = step["position"].as_i64();
        let operation = if action == "insert" {
            session.replicas[by].type_char(position, step["char"].as_str().as_bytes()[0])
        } else {
            session.replicas[by].erase(position)
        };
        session.made(operation, by);
    }
    for number in 0..session.operations.len() {
        // whatever is still on its way arrives in the end
        for to in 0..2 {
            session.deliver(number, to);
        }
    }
    let a = session.replicas[0].text();
    let b = session.replicas[1].text();
    if a != b {
        t.note(format!("The replicas disagree: A reads {a} and B reads {b}"));
    } else if input.contains("meant") && a != input["meant"].as_str() {
        t.note(format!(
            "Both replicas read {a}. They agree, but each author meant {}: the same text everywhere is all that is \
             promised, not the text anyone wanted",
            input["meant"].as_str()
        ));
    } else {
        t.note(format!("Both replicas read {a}: the same operations, applied in different orders, gave the same text"));
    }
}
