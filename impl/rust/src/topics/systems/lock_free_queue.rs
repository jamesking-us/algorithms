//! Lock-free queue (Michael and Scott): a linked list with a dummy node at the front, changed only
//! by compare-and-swap. A thread reads the shared pointers into locals, decides what the next state
//! should be, and installs it with one compare-and-swap that succeeds only if the pointer still has
//! the value the thread read; otherwise it reads again. An enqueue takes two steps (link the node,
//! then move the tail), so any thread that finds the tail lagging moves it forward itself.
//!
//! The same file runs a lock-free stack with a free list, to show the ABA problem: a compare-and-swap
//! cannot tell "unchanged" from "changed and changed back", unless a version counter is compared too.
//!
//! The threads are interleaved one shared-memory step at a time by a scripted schedule.

use algoviz::prelude::*;

const OP: i64 = 0; // the first column of the threads table: what the thread is doing
// the queue's steps, and their columns
const HEAD: i64 = 1;
const TAIL: i64 = 2;
const NEXT: i64 = 3;
const CAS_NEXT: i64 = 4;
const CAS_TAIL: i64 = 5;
const CAS_HEAD: i64 = 6;
const QUEUE_COLUMNS: [&str; 7] = ["op", "head", "tail", "next", "CAS next", "CAS tail", "CAS head"];
// the stack's steps, and their columns
const TOP: i64 = 1;
const AFTER: i64 = 2;
const CAS_TOP: i64 = 3;
const VERSION: i64 = 4;
const STACK_COLUMNS: [&str; 5] = ["op", "top", "next", "CAS top", "version"];
const MAX_STEPS: usize = 400; // the scheduler stops here whatever happens

struct Op {
    kind: String,
    value: i64,
}

/// One thread: its list of operations, where it is in the current one, and its local variables.
struct Thread {
    ops: Vec<Op>,
    at: usize,           // the operation it is on
    pc: i64,             // the column of its next step; -1 between operations
    node: Option<Node>,  // the node it is adding
    first: Option<Node>, // its snapshot of head (queue) or top (stack)
    tail: Option<Node>,
    next: Option<Node>,
    version: i64,
    linked: bool,    // an enqueue has linked its node and only has the tail left to move
    stale: bool,     // a compare-and-swap failed: the snapshot is to be thrown away and read again
    failed_at: i64,  // the column of that compare-and-swap
    shown: Vec<i64>, // the columns of its row that hold a snapshot or a result
}

impl Thread {
    fn finished(&self) -> bool {
        self.at == self.ops.len()
    }
}

fn read_threads(threads: &Json) -> Vec<Thread> {
    let mut result = Vec::new();
    for ops in threads.as_array() {
        let mut parsed = Vec::new();
        for op in ops.as_array() {
            let value = if op.len() > 1 { op[1].as_i64() } else { 0 };
            parsed.push(Op { kind: op[0].as_str().to_string(), value });
        }
        result.push(Thread {
            ops: parsed,
            at: 0,
            pc: -1,
            node: None,
            first: None,
            tail: None,
            next: None,
            version: 0,
            linked: false,
            stale: false,
            failed_at: -1,
            shown: Vec::new(),
        });
    }
    result
}

fn thread_names(count: usize) -> Vec<String> {
    (0..count).map(|i| format!("T{i}")).collect()
}

fn joined(values: &[i64]) -> String {
    values.iter().map(|v| v.to_string()).collect::<Vec<_>>().join(" ")
}

/// What the queue and the stack share: the threads, their table, and the scheduler.
struct Machine {
    t: Tracer,
    threads: Vec<Thread>,
    table: TracedGrid,
    label: Vec<String>, // by node number
    results: Vec<i64>,
    failed: i64, // compare-and-swaps that failed
    running: Option<usize>,
}

impl Machine {
    fn new<S: AsRef<str>>(columns: &[S], threads: &Json, t: &Tracer) -> Machine {
        let threads = read_threads(threads);
        let table = t.table("threads", &thread_names(threads.len()), columns);
        Machine { t: t.clone(), threads, table, label: Vec::new(), results: Vec::new(), failed: 0, running: None }
    }

    fn name(&self, node: Option<Node>) -> String {
        match node {
            None => "nil".to_string(),
            Some(node) => self.label[node.id()].clone(),
        }
    }

    /// Write a snapshot or a result into thread i's row.
    fn show(&mut self, i: usize, column: i64, text: &str) {
        self.table.set_text(i, column, text);
        self.threads[i].shown.push(column);
    }

    /// Move thread i to its next step. A failed compare-and-swap stays marked until the row is wiped.
    fn go(&mut self, i: usize, column: i64) {
        let th = &mut self.threads[i];
        if th.pc >= 0 {
            self.table.mark(i, th.pc, if th.pc == th.failed_at { "target" } else { "idle" });
        }
        th.pc = column;
        if column >= 0 {
            self.table.mark(i, column, "active");
        }
    }

    /// Forget thread i's snapshot: it is about to read everything again.
    fn wipe(&mut self, i: usize) {
        let th = &mut self.threads[i];
        for &column in &th.shown {
            self.table.clear(i, column);
        }
        if th.failed_at >= 0 {
            self.table.mark(i, th.failed_at, if th.failed_at == th.pc { "active" } else { "idle" });
        }
        th.shown.clear();
        th.failed_at = -1;
        th.stale = false;
    }

    fn fail(&mut self, i: usize, column: i64, why: &str) {
        self.show(i, column, "fail");
        self.threads[i].failed_at = column;
        self.failed += 1;
        self.t.set("failed compare-and-swaps", self.failed);
        self.t.note(format!("T{i}: {why}"));
    }

    /// Send thread i back to its first step. Its row keeps the failed attempt until it runs again.
    fn retry(&mut self, i: usize, column: i64) {
        self.threads[i].stale = true;
        self.go(i, column);
    }

    fn finish(&mut self, i: usize) {
        self.threads[i].at += 1;
        self.go(i, -1);
        if self.threads[i].finished() {
            self.table.mark(i, OP, "done");
        }
    }

    fn all_finished(&self) -> bool {
        self.threads.iter().all(|th| th.finished())
    }
}

trait Simulated {
    fn machine(&mut self) -> &mut Machine;
    fn begin(&mut self, i: usize);
    fn step(&mut self, i: usize);

    /// Run the scripted steps, then let the threads take turns until every operation is done.
    fn simulate(&mut self, schedule: &str) {
        let schedule = schedule.as_bytes();
        let mut steps = 0;
        let mut turn = 0;
        let count = self.machine().threads.len();
        while steps < MAX_STEPS && !self.machine().all_finished() {
            let i = if steps < schedule.len() {
                (schedule[steps] - b'0') as usize
            } else {
                let i = turn % count;
                turn += 1;
                i
            };
            steps += 1;
            let m = self.machine();
            if i >= count || m.threads[i].finished() {
                continue;
            }
            if m.running != Some(i) {
                m.running = Some(i);
                m.t.set("running", format!("T{i}"));
            }
            if m.threads[i].pc < 0 {
                m.wipe(i);
                self.begin(i);
            } else if m.threads[i].stale {
                m.wipe(i);
            }
            self.step(i);
        }
    }
}

struct MichaelScottQueue {
    m: Machine,
    nodes: TracedNodes,
    taken: TracedList<i64>,
    head: Node,
    tail: Node,
}

impl MichaelScottQueue {
    fn new(initial: &[i64], threads: &Json, t: &Tracer) -> MichaelScottQueue {
        let mut m = Machine::new(&QUEUE_COLUMNS, threads, t);
        let mut nodes = t.nodes("queue", "list");
        let taken = t.list::<i64>("dequeued");
        let head = Self::create(&mut m, &mut nodes, 0, "D"); // the dummy node: the first value is in the node after head
        nodes.mark(head, "visited");
        let mut tail = head;
        for &value in initial {
            let node = Self::create(&mut m, &mut nodes, value, &value.to_string());
            nodes.set_next(tail, node);
            tail = node;
        }
        nodes.pointer("head", head);
        nodes.pointer("tail", tail);
        MichaelScottQueue { m, nodes, taken, head, tail }
    }

    /// The values in the queue, front first, untraced.
    fn contents(&self) -> Vec<i64> {
        let mut values = Vec::new();
        let mut node = self.nodes.next(self.head);
        while let Some(n) = node {
            values.push(self.nodes.peek(n));
            node = self.nodes.next(n);
        }
        values
    }

    fn create(m: &mut Machine, nodes: &mut TracedNodes, value: i64, label: &str) -> Node {
        let node = nodes.create_labelled(value, label);
        m.label.push(label.to_string());
        node
    }
}

impl Simulated for MichaelScottQueue {
    fn machine(&mut self) -> &mut Machine {
        &mut self.m
    }

    fn begin(&mut self, i: usize) {
        let th = &self.m.threads[i];
        let kind = th.ops[th.at].kind.clone();
        let value = th.ops[th.at].value;
        self.m.table.set_text(i, OP, &kind);
        self.m.threads[i].linked = false;
        if kind == "enq" {
            let node = Self::create(&mut self.m, &mut self.nodes, value, &value.to_string()); // private until it is linked
            self.m.threads[i].node = Some(node);
            self.m.go(i, TAIL);
        } else {
            self.m.go(i, HEAD);
        }
    }

    /// Thread i takes its next step: one read or one compare-and-swap of shared memory.
    fn step(&mut self, i: usize) {
        let enqueue = {
            let th = &self.m.threads[i];
            th.ops[th.at].kind == "enq"
        };
        let who = format!("T{i}");
        let pc = self.m.threads[i].pc;
        if pc == HEAD {
            self.m.threads[i].first = Some(self.head);
            let text = self.m.name(Some(self.head));
            self.m.show(i, HEAD, &text);
            self.m.go(i, TAIL);
        } else if pc == TAIL {
            self.m.threads[i].tail = Some(self.tail);
            let text = self.m.name(Some(self.tail));
            self.m.show(i, TAIL, &text);
            self.m.go(i, NEXT);
        } else if pc == NEXT {
            let th = &self.m.threads[i];
            let next = if enqueue { self.nodes.next(th.tail.unwrap()) } else { self.nodes.next(th.first.unwrap()) };
            self.m.threads[i].next = next;
            let text = self.m.name(next);
            self.m.show(i, NEXT, &text);
            let th = &self.m.threads[i];
            if enqueue {
                if next.is_none() {
                    self.m.go(i, CAS_NEXT);
                } else {
                    self.m.t.note(format!(
                        "{who}: a node already follows the tail it read, so the tail is lagging. Help it forward first"
                    ));
                    self.m.go(i, CAS_TAIL);
                }
            } else if th.first != th.tail {
                self.m.go(i, CAS_HEAD);
            } else if next.is_none() {
                self.m
                    .t
                    .note(format!("{who}: head and tail are the same node and nothing follows it: the queue is empty"));
                self.m.finish(i);
            } else {
                self.m.t.note(format!(
                    "{who}: head and tail are the same node, yet a node follows it: the tail is lagging. Help it forward first"
                ));
                self.m.go(i, CAS_TAIL);
            }
        } else if pc == CAS_NEXT {
            // link the new node after the tail this thread read, if nothing follows it yet
            let tail = self.m.threads[i].tail.unwrap();
            if self.nodes.next(tail).is_none() {
                let node = self.m.threads[i].node;
                self.nodes.set_next(tail, node);
                self.m.show(i, CAS_NEXT, "ok");
                self.m.threads[i].linked = true;
                self.m.go(i, CAS_TAIL);
            } else {
                let why = format!(
                    "{}.next is no longer nil: another thread linked its node first. Read again",
                    self.m.name(Some(tail))
                );
                self.m.fail(i, CAS_NEXT, &why);
                self.m.retry(i, TAIL);
            }
        } else if pc == CAS_TAIL {
            // move the shared tail on, if it is still the node this thread read
            let th = &self.m.threads[i];
            let linked = th.linked;
            let target = if linked { th.node } else { th.next };
            if Some(self.tail) == th.tail {
                self.tail = target.unwrap();
                self.nodes.pointer("tail", target);
                self.m.show(i, CAS_TAIL, "ok");
            } else if linked {
                self.m.fail(i, CAS_TAIL, "the tail has moved already: another thread helped. Nothing is left to do");
            } else {
                self.m.fail(i, CAS_TAIL, "the tail has moved already. Read again");
            }
            if linked {
                self.m.finish(i);
            } else {
                self.m.retry(i, if enqueue { TAIL } else { HEAD });
            }
        } else {
            // CAS_HEAD: move the shared head on, if it is still the node this thread read
            if Some(self.head) == self.m.threads[i].first {
                let old = self.head;
                self.head = self.m.threads[i].next.unwrap();
                self.nodes.pointer("head", self.head);
                let value = self.nodes.value(self.head);
                self.nodes.mark(self.head, "visited"); // the node whose value was taken is the new dummy
                self.nodes.free(old);
                self.taken.append(value);
                self.m.results.push(value);
                self.m.show(i, CAS_HEAD, "ok");
                self.m.finish(i);
            } else {
                self.m.fail(i, CAS_HEAD, "the head has moved: another thread took that value. Read again");
                self.m.retry(i, HEAD);
            }
        }
    }
}

/// A lock-free stack whose popped nodes go to a free list and are handed out again, oldest first.
struct TreiberStack {
    m: Machine,
    versioned: bool,
    nodes: TracedNodes,
    taken: TracedList<i64>,
    value: Vec<i64>, // by node number
    free: Vec<Node>,
    top: Option<Node>,
    changes: i64, // successful compare-and-swaps of top: the version counter, when one is used
}

impl TreiberStack {
    fn new(initial: &[i64], threads: &Json, versioned: bool, t: &Tracer) -> TreiberStack {
        let columns = if versioned { &STACK_COLUMNS[..] } else { &STACK_COLUMNS[..4] };
        let m = Machine::new(columns, threads, t);
        let mut stack = TreiberStack {
            m,
            versioned,
            nodes: t.nodes("stack", "list"),
            taken: t.list::<i64>("popped"),
            value: Vec::new(),
            free: Vec::new(),
            top: None,
            changes: 0,
        };
        let mut below: Option<Node> = None;
        for &value in initial {
            // the top of the stack comes first
            let node = stack.allocate(value);
            match below {
                None => stack.top = Some(node),
                Some(b) => stack.nodes.set_next(b, node),
            }
            below = Some(node);
        }
        stack.nodes.pointer("top", stack.top);
        if versioned {
            t.set("version", 0);
        }
        stack
    }

    /// The values on the stack, top first, untraced. Follows at most as many links as there are nodes.
    fn contents(&self) -> Vec<i64> {
        let mut values = Vec::new();
        let mut node = self.top;
        while let Some(n) = node {
            if values.len() >= self.m.label.len() {
                break;
            }
            values.push(self.value[n.id()]);
            node = self.nodes.next(n);
        }
        values
    }

    /// Is free memory linked into the stack?
    fn corrupt(&self) -> bool {
        let mut node = self.top;
        for _ in 0..self.m.label.len() + 1 {
            let Some(n) = node else {
                return false;
            };
            if self.free.contains(&n) {
                return true;
            }
            node = self.nodes.next(n);
        }
        true // more links than nodes: the stack goes round in a circle
    }

    /// A node for the value: the one freed longest ago, or a new one if none is free.
    fn allocate(&mut self, value: i64) -> Node {
        let node = if !self.free.is_empty() {
            let node = self.free.remove(0);
            self.nodes.mark(node, "idle");
            self.value[node.id()] = value;
            node
        } else {
            let label = ((b'A' + self.m.label.len() as u8) as char).to_string();
            let node = self.nodes.create_labelled(value, &label);
            self.m.label.push(label);
            self.value.push(value);
            node
        };
        self.nodes.note(node, value.to_string());
        node
    }
}

impl Simulated for TreiberStack {
    fn machine(&mut self) -> &mut Machine {
        &mut self.m
    }

    fn begin(&mut self, i: usize) {
        let th = &self.m.threads[i];
        let kind = th.ops[th.at].kind.clone();
        self.m.table.set_text(i, OP, &kind);
        self.m.threads[i].node = None;
        self.m.go(i, TOP);
    }

    /// Thread i takes its next step: one read or one compare-and-swap of shared memory.
    fn step(&mut self, i: usize) {
        let (kind, value) = {
            let th = &self.m.threads[i];
            (th.ops[th.at].kind.clone(), th.ops[th.at].value)
        };
        let who = format!("T{i}");
        let pc = self.m.threads[i].pc;
        if pc == TOP {
            if kind == "push" && self.m.threads[i].node.is_none() {
                let node = self.allocate(value);
                self.m.threads[i].node = Some(node);
            }
            self.m.threads[i].first = self.top;
            self.m.threads[i].version = self.changes;
            let text = self.m.name(self.top);
            self.m.show(i, TOP, &text);
            if self.versioned {
                let version = self.m.threads[i].version.to_string();
                self.m.show(i, VERSION, &version);
            }
            let first = self.m.threads[i].first;
            if kind == "push" {
                let node = self.m.threads[i].node.unwrap();
                self.nodes.set_next(node, first); // its own node, not yet shared
                self.m.go(i, CAS_TOP);
            } else if first.is_none() {
                self.m.t.note(format!("{who}: top is nil: the stack is empty"));
                self.m.finish(i);
            } else {
                self.m.go(i, AFTER);
            }
        } else if pc == AFTER {
            let next = self.nodes.next(self.m.threads[i].first.unwrap());
            self.m.threads[i].next = next;
            let text = self.m.name(next);
            self.m.show(i, AFTER, &text);
            self.m.go(i, CAS_TOP);
        } else {
            // CAS_TOP: change the shared top, if it is still the node (and the version) this thread read
            let th = &self.m.threads[i];
            let (first, version) = (th.first, th.version);
            let same_node = self.top == first;
            if same_node && (version == self.changes || !self.versioned) {
                if version != self.changes {
                    let top = self.m.name(self.top);
                    self.m.t.note(format!(
                        "{who}: top is {top}, as it was when {who} read it, so the compare-and-swap succeeds. But top changed {} times in between: this is not the {top} that {who} saw",
                        self.changes - version
                    ));
                }
                if kind == "push" {
                    self.top = self.m.threads[i].node;
                } else {
                    self.top = self.m.threads[i].next;
                    let first = first.unwrap();
                    let value = self.value[first.id()];
                    self.taken.append(value);
                    self.m.results.push(value);
                    self.free.push(first);
                    self.nodes.mark(first, "frontier");
                }
                self.changes += 1;
                self.nodes.pointer("top", self.top);
                if self.versioned {
                    self.m.t.set("version", self.changes);
                }
                self.m.show(i, CAS_TOP, "ok");
                self.m.finish(i);
            } else {
                if same_node {
                    let why = format!(
                        "top is {} again, but the version is {}, not {version}: the stack changed in between. Read again",
                        self.m.name(self.top),
                        self.changes
                    );
                    self.m.fail(i, CAS_TOP, &why);
                } else {
                    self.m.fail(i, CAS_TOP, "top has changed. Read again");
                }
                self.m.retry(i, TOP);
            }
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "Next step");
    t.legend("target", "Failed compare-and-swap");
    t.legend("done", "Thread finished");
    let initial = input["initial"].as_i64_vec();
    if input["structure"].as_str() == "queue" {
        t.legend("visited", "Dummy node");
        let mut queue = MichaelScottQueue::new(&initial, &input["threads"], t);
        queue.simulate(input["schedule"].as_str());
        t.set("left in the queue", joined(&queue.contents()));
    } else {
        t.legend("frontier", "Free memory");
        let mut stack = TreiberStack::new(&initial, &input["threads"], input["versioned"].as_bool(), t);
        stack.simulate(input["schedule"].as_str());
        t.set("left on the stack", joined(&stack.contents()));
        if stack.corrupt() {
            t.note(
                "The stack is corrupt: top leads to free memory, which the allocator may hand out again at any time",
            );
        }
    }
}
