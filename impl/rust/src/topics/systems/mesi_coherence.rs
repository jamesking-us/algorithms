//! MESI cache coherence: several cores each keep copies of memory lines in a private cache, and every
//! copy is in one of four states. Modified: the only copy, changed, memory is stale. Exclusive: the only
//! copy, unchanged. Shared: one of several unchanged copies. Invalid: unusable. A core that misses, or
//! wants to write a line it does not own, puts a message on the shared bus; every other cache watches the
//! bus (snoops) and gives up or downgrades its copy, writing a modified line back to memory first. So at
//! any moment a line has either one writer or any number of readers.

use std::collections::BTreeSet;

use algoviz::prelude::*;

// bus messages, as counted
const READ: usize = 0;
const READ_EXCLUSIVE: usize = 1;
const INVALIDATE: usize = 2;
const WRITE_BACK: usize = 3;
const MESSAGES: [&str; 4] = ["read", "read-excl", "invalidate", "write-back"];

fn mark_of(state: char) -> &'static str {
    match state {
        'M' => "path",
        'E' => "done",
        'S' => "tree",
        _ => "rejected",
    }
}

fn line_name(line: usize) -> String {
    ((b'A' + line as u8) as char).to_string()
}

fn words_of(data: &[i64]) -> String {
    data.iter().map(|w| w.to_string()).collect::<Vec<_>>().join(",")
}

/// One line of a core's cache: which memory line it holds, in what state, and the words.
#[derive(Clone)]
struct Line {
    line: Option<usize>, // the memory line held, None if none
    state: char,
    data: Vec<i64>,
}

/// The memory, the cores' caches and the bus that joins them.
struct Bus {
    t: Tracer,
    slots: usize,
    memory: Vec<Vec<i64>>,
    caches: Vec<Vec<Line>>,
    table: TracedGrid,
    messages: TracedGrid,
    count: [i64; 4],
    explained: BTreeSet<String>,
}

impl Bus {
    fn new(cores: usize, slots: usize, lines: usize, words: usize, t: &Tracer) -> Bus {
        let empty = Line { line: None, state: 'I', data: vec![0; words] };
        let mut bus = Bus {
            t: t.clone(),
            slots,
            memory: vec![vec![0; words]; lines],
            caches: vec![vec![empty; slots]; cores],
            table: t.table("caches", &Self::row_names(cores), &Self::column_names(lines)),
            messages: t.table("bus messages", &MESSAGES, &["sent"]),
            count: [0; 4],
            explained: BTreeSet::new(),
        };
        for message in 0..MESSAGES.len() {
            bus.messages.set(message, 0, 0);
        }
        for line in 0..lines {
            bus.show_memory(line);
        }
        bus
    }

    fn read(&mut self, core: usize, address: usize, words: usize) {
        let line = address / words;
        let name = line_name(line);
        let entry = self.slot(core, line);
        if entry.line == Some(line) && entry.state != 'I' {
            self.t.set("bus", format!("nothing: core {core} has {name} ({})", entry.state));
            return;
        }
        self.make_room(core, line);
        self.t.set("bus", format!("core {core}: read {name}"));
        self.send(READ);
        let shared = self.snoop(core, line, false);
        let data = self.memory[line].clone();
        let entry = self.slot_mut(core, line);
        entry.line = Some(line);
        entry.data = data;
        self.set_state(core, line, if shared { 'S' } else { 'E' });
        if !shared {
            self.explain(
                "exclusive",
                &format!(
                    "No other cache has {name}: core {core} gets it Exclusive, and may later write it without asking anyone"
                ),
            );
        } else {
            self.explain(
                "shared",
                &format!(
                    "Another cache has {name} too: both copies are Shared, and either core must ask before writing"
                ),
            );
        }
    }

    fn write(&mut self, core: usize, address: usize, words: usize, value: i64) {
        let line = address / words;
        let word = address % words;
        let name = line_name(line);
        let who = core.to_string();
        let entry = self.slot(core, line);
        if entry.line == Some(line) && (entry.state == 'M' || entry.state == 'E') {
            if entry.state == 'E' {
                self.explain(
                    "silent",
                    &format!(
                        "Core {who} holds {name} Exclusive: it writes without a bus message, and the line becomes Modified"
                    ),
                );
            }
            self.t.set("bus", format!("nothing: core {who} owns {name}"));
        } else if entry.line == Some(line) && entry.state == 'S' {
            self.t.set("bus", format!("core {who}: invalidate {name}"));
            self.send(INVALIDATE);
            self.snoop(core, line, true);
            self.explain(
                "invalidate",
                &format!("Core {who} has {name} Shared: before writing it tells the other caches to drop their copies"),
            );
        } else {
            self.make_room(core, line);
            self.t.set("bus", format!("core {who}: read-exclusive {name}"));
            self.send(READ_EXCLUSIVE);
            self.snoop(core, line, true);
            let data = self.memory[line].clone();
            let entry = self.slot_mut(core, line);
            entry.line = Some(line);
            entry.data = data;
            self.explain(
                "rfo",
                &format!(
                    "Core {who} does not have {name}: it reads it for ownership, which invalidates every other copy in the same message"
                ),
            );
        }
        self.slot_mut(core, line).data[word] = value;
        self.set_state(core, line, 'M');
    }

    fn row_names(cores: usize) -> Vec<String> {
        let mut names: Vec<String> = (0..cores).map(|c| format!("core {c}")).collect();
        names.push("memory".to_string());
        names
    }

    fn column_names(lines: usize) -> Vec<String> {
        (0..lines).map(line_name).collect()
    }

    fn slot(&self, core: usize, line: usize) -> &Line {
        &self.caches[core][line % self.slots]
    }

    fn slot_mut(&mut self, core: usize, line: usize) -> &mut Line {
        &mut self.caches[core][line % self.slots]
    }

    /// A note the first time each situation arises.
    fn explain(&mut self, key: &str, text: &str) {
        if self.explained.insert(key.to_string()) {
            self.t.note(text);
        }
    }

    fn send(&mut self, message: usize) {
        self.count[message] += 1;
        self.messages.set(message, 0, self.count[message]);
    }

    fn show_memory(&mut self, line: usize) {
        let text = words_of(&self.memory[line]);
        self.table.set_text(self.caches.len(), line, &text);
    }

    /// Draw a core's copy of a line: its state, and its words if they can be used.
    fn show(&mut self, core: usize, line: usize) {
        let entry = &self.caches[core][line % self.slots];
        let text =
            if entry.state == 'I' { "I".to_string() } else { format!("{} {}", entry.state, words_of(&entry.data)) };
        let (held, state) = (entry.line.unwrap(), entry.state);
        self.table.set_text(core, held, &text);
        self.table.mark(core, held, mark_of(state));
    }

    /// Set the state of `core`'s copy in the slot where `line` goes.
    fn set_state(&mut self, core: usize, line: usize, state: char) {
        self.slot_mut(core, line).state = state;
        self.show(core, line);
    }

    /// A modified copy goes back to memory, which is up to date again.
    fn write_back(&mut self, core: usize, line: usize) {
        self.send(WRITE_BACK);
        let entry = self.slot(core, line);
        let (held, data) = (entry.line.unwrap(), entry.data.clone());
        self.memory[held] = data;
        self.show_memory(held);
    }

    /// The slot of `core`'s cache where `line` goes, emptied if it holds another line.
    fn make_room(&mut self, core: usize, line: usize) {
        let entry = self.slot(core, line);
        if let Some(held) = entry.line
            && held != line
        {
            let name = line_name(held);
            if entry.state == 'M' {
                self.explain(
                    "evict",
                    &format!(
                        "Core {core} needs the slot that holds line {name}, which it has modified: it writes {name} back to memory before dropping it"
                    ),
                );
                self.write_back(core, line);
            }
            self.table.clear(core, held);
            self.table.mark(core, held, "idle");
            let entry = self.slot_mut(core, line);
            entry.line = None;
            entry.state = 'I';
        }
    }

    /// Every other cache sees `core`'s message about `line`: a modified copy is written back; for a read the
    /// copies become shared, for a read-exclusive or an invalidate they become invalid. Returns whether any
    /// other cache held a copy.
    fn snoop(&mut self, core: usize, line: usize, exclusive: bool) -> bool {
        let name = line_name(line);
        let mut shared = false;
        for other in 0..self.caches.len() {
            let entry = self.slot(other, line);
            if other == core || entry.line != Some(line) || entry.state == 'I' {
                continue;
            }
            shared = true;
            if entry.state == 'M' {
                self.explain(
                    "flush",
                    &format!(
                        "Core {other} holds {name} modified, so memory is stale: it writes the line back as it answers core {core}"
                    ),
                );
                self.write_back(other, line);
            }
            if exclusive {
                self.set_state(other, line, 'I');
            } else if self.slot(other, line).state != 'S' {
                self.set_state(other, line, 'S');
            }
        }
        shared
    }
}

/// An operation as it is shown in the program queue, such as "c1 write A0=5".
fn describe(op: &Json, words: usize) -> String {
    let address = op[2].as_usize();
    let place = format!("{}{}", line_name(address / words), address % words);
    let core = format!("c{}", op[0].as_i64());
    if op[1].as_str() == "read" {
        return format!("{core} read {place}");
    }
    format!("{core} write {place}={}", op[3].as_i64())
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("path", "Modified");
    t.legend("done", "Exclusive");
    t.legend("tree", "Shared");
    t.legend("rejected", "Invalid");
    let words = input["words"].as_usize();
    let mut bus = Bus::new(input["cores"].as_usize(), input["slots"].as_usize(), input["lines"].as_usize(), words, t);
    let mut program = t.symbol_queue("program");
    let ops = input["ops"].as_array();
    for op in ops {
        program.push(&describe(op, words));
    }
    for op in ops {
        program.pop();
        let core = op[0].as_usize();
        let address = op[2].as_usize();
        if op[1].as_str() == "read" {
            bus.read(core, address, words);
        } else {
            bus.write(core, address, words, op[3].as_i64());
        }
    }
    t.set("bus", Json::Null);
    let count = bus.count;
    let total = count[0] + count[1] + count[2] + count[3];
    t.note(format!(
        "Bus messages: {total} for {} operations, {} of them write-backs to memory",
        ops.len(),
        count[WRITE_BACK]
    ));
}
