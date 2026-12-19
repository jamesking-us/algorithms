//! Spinlocks and read-copy-update, with threads interleaved one shared-memory step at a time by a
//! scripted schedule.
//!
//! - Test-and-set: a thread atomically sets a flag and looks at the old value; 0 means it got the lock.
//!   Whoever happens to try first after a release wins, so a thread can starve.
//! - Ticket lock: a thread takes the next number and waits until "now serving" reaches it: first come,
//!   first served.
//! - MCS lock: a thread appends its own node to a queue with one atomic swap of the tail and spins on a
//!   flag in its own node; the holder hands the lock on by clearing its successor's flag.
//! - Read-copy-update: readers take no lock at all. A writer copies the data, changes the copy, publishes
//!   it with one pointer store, and frees the old version only after every reader that might still be
//!   using it has finished (the grace period).

use algoviz::prelude::*;

// columns of the threads table
const DOING: usize = 0;
const ACQUIRED: usize = 1;
const SPINS: usize = 2;
const EXTRA: usize = 3;
const MAX_STEPS: usize = 600; // the scheduler stops here whatever happens

struct Thread {
    phase: &'static str,
    done: i64, // acquisitions (or reads, or updates) finished
    spins: i64,
    left: i64, // steps left in the critical section, or in the read
    ticket: i64,
    node: Option<Node>, // its MCS queue node, or the version a reader holds
    predecessor: Option<Node>,
    shown: String,
}

impl Thread {
    fn new() -> Thread {
        Thread {
            phase: "start",
            done: 0,
            spins: 0,
            left: 0,
            ticket: 0,
            node: None,
            predecessor: None,
            shown: String::new(),
        }
    }
}

/// What every mechanism shares: the threads, their table, and the scheduler.
struct Machine {
    t: Tracer,
    rounds: i64,
    critical: i64,
    names: Vec<String>,
    threads: Vec<Thread>,
    table: TracedGrid,
    now: usize, // steps taken
    chart: Option<TracedPlot>,
}

impl Machine {
    fn new<S: AsRef<str>>(input: &Json, names: Vec<String>, columns: &[S], t: &Tracer) -> Machine {
        let mut table = t.table("threads", &names, columns);
        for i in 0..names.len() {
            table.set(i, ACQUIRED, 0);
            table.set(i, SPINS, 0);
        }
        Machine {
            t: t.clone(),
            rounds: input["rounds"].as_i64(),
            critical: input["critical"].as_i64(),
            threads: (0..names.len()).map(|_| Thread::new()).collect(),
            names,
            table,
            now: 0,
            chart: None,
        }
    }

    /// Say what thread i is doing, if that has changed.
    fn show(&mut self, i: usize, text: &str, state: &str) {
        let th = &mut self.threads[i];
        if th.shown != text {
            th.shown = text.to_string();
            self.table.set_text(i, DOING, text);
            self.table.mark(i, DOING, state);
        }
    }

    fn spin(&mut self, i: usize) {
        let th = &mut self.threads[i];
        th.spins += 1;
        self.table.set(i, SPINS, th.spins);
    }

    /// Thread i is in its critical section.
    fn enter(&mut self, i: usize) {
        let th = &mut self.threads[i];
        th.phase = "critical";
        th.left = self.critical;
        self.show(i, "holding", "path");
    }

    fn finish_round(&mut self, i: usize) {
        let th = &mut self.threads[i];
        th.done += 1;
        let done = th.done;
        self.table.set(i, ACQUIRED, done);
        if let Some(chart) = &self.chart {
            chart.add(&self.names[i], self.now, done);
        }
        if done == self.rounds {
            self.threads[i].phase = "finished";
            self.show(i, "done", "done");
        } else {
            self.threads[i].phase = "start";
            self.show(i, "outside", "idle");
        }
    }

    fn finished(&self) -> bool {
        self.threads.iter().all(|th| th.phase == "finished")
    }
}

trait Simulated {
    fn machine(&mut self) -> &mut Machine;
    fn step(&mut self, i: usize);

    /// Run the scripted steps, then let the threads take turns until all are finished.
    fn simulate(&mut self, schedule: &str) {
        let schedule = schedule.as_bytes();
        let mut turn = 0;
        let count = self.machine().threads.len();
        loop {
            let m = self.machine();
            if m.now >= MAX_STEPS || m.finished() {
                break;
            }
            let i = if m.now < schedule.len() {
                (schedule[m.now] - b'0') as usize
            } else {
                let i = turn % count;
                turn += 1;
                i
            };
            m.now += 1;
            if i < count && m.threads[i].phase != "finished" {
                self.step(i);
            }
        }
    }

    /// The last point of each thread's line in the chart, and the closing note.
    fn conclude(&mut self) {
        let m = self.machine();
        if let Some(chart) = &m.chart {
            for i in 0..m.threads.len() {
                chart.add(&m.names[i], m.now, m.threads[i].done);
            }
        }
        let spins: Vec<String> =
            (0..m.threads.len()).map(|i| format!("{} {}", m.names[i], m.threads[i].spins)).collect();
        m.t.note(format!("Finished after {} steps. Steps spent spinning: {}", m.now, spins.join(", ")));
    }
}

fn thread_names(input: &Json) -> Vec<String> {
    (0..input["threads"].as_i64()).map(|i| format!("T{i}")).collect()
}

fn lock_columns(kind: &str) -> Vec<&'static str> {
    let mut columns = vec!["doing", "acquired", "spins"];
    if kind == "ticket" {
        columns.push("ticket");
    }
    columns
}

/// A spinlock of one of three kinds, each thread taking it `rounds` times.
struct Lock {
    m: Machine,
    kind: String,
    flag: i64, // test-and-set: 1 while the lock is held
    next_ticket: i64,
    serving: i64,
    tail: Option<Node>, // MCS: the last node in the queue
    queue: Option<TracedNodes>,
}

impl Lock {
    fn new(input: &Json, t: &Tracer) -> Lock {
        let kind = input["mechanism"].as_str().to_string();
        let mut m = Machine::new(input, thread_names(input), &lock_columns(&kind), t);
        let steps: Vec<&str> = m.names.iter().map(|name| name.as_str()).collect();
        let chart = t.plot_with(
            "times acquired",
            &m.names,
            "step",
            "acquisitions",
            &PlotOptions { steps: &steps, ..Default::default() },
        );
        for name in &m.names {
            chart.add(name, 0, 0);
        }
        m.chart = Some(chart);
        let mut queue = None;
        if kind == "tas" {
            t.set("lock", 0);
        } else if kind == "ticket" {
            t.set("next ticket", 0);
            t.set("now serving", 0);
        } else {
            queue = Some(t.nodes("queue", "list"));
        }
        Lock { m, kind, flag: 0, next_ticket: 0, serving: 0, tail: None, queue }
    }

    /// One atomic test-and-set: write 1 into the flag and look at what was there.
    fn test_and_set(&mut self, i: usize) {
        let old = self.flag;
        self.flag = 1;
        if old == 0 {
            self.m.t.set("lock", 1);
            self.m.enter(i);
        } else {
            self.m.spin(i);
            self.m.show(i, "waiting", "frontier");
        }
    }

    fn ticket(&mut self, i: usize) {
        if self.m.threads[i].phase == "start" {
            // one atomic fetch-and-add
            self.m.threads[i].ticket = self.next_ticket;
            self.next_ticket += 1;
            self.m.t.set("next ticket", self.next_ticket);
            self.m.table.set(i, EXTRA, self.m.threads[i].ticket);
            self.m.threads[i].phase = "waiting";
            self.m.show(i, "waiting", "frontier");
        } else if self.serving == self.m.threads[i].ticket {
            self.m.enter(i);
        } else {
            self.m.spin(i);
        }
    }

    fn mcs(&mut self, i: usize) {
        let queue = self.queue.as_mut().unwrap();
        let phase = self.m.threads[i].phase;
        if phase == "start" {
            // one atomic swap: the tail becomes this thread's node
            let node = queue.create_labelled(1, &self.m.names[i]);
            self.m.threads[i].node = Some(node);
            self.m.threads[i].predecessor = self.tail;
            self.tail = Some(node);
            queue.pointer("tail", self.tail);
            if self.m.threads[i].predecessor.is_none() {
                queue.set_value(node, 0);
                queue.mark(node, "path");
                self.m.enter(i);
            } else {
                self.m.threads[i].phase = "linking";
                self.m.show(i, "linking", "frontier");
            }
        } else if phase == "linking" {
            let th = &self.m.threads[i];
            queue.set_next(th.predecessor.unwrap(), th.node);
            self.m.threads[i].phase = "waiting";
            self.m.show(i, "waiting", "frontier");
        } else {
            let node = self.m.threads[i].node.unwrap();
            if queue.value(node) == 0 {
                // a read of its own node only
                queue.mark(node, "path");
                self.m.enter(i);
            } else {
                self.m.spin(i);
            }
        }
    }

    fn release(&mut self, i: usize) {
        if self.kind == "tas" {
            self.flag = 0;
            self.m.t.set("lock", 0);
        } else if self.kind == "ticket" {
            self.serving += 1;
            self.m.t.set("now serving", self.serving);
        } else {
            let queue = self.queue.as_mut().unwrap();
            let node = self.m.threads[i].node.unwrap();
            match queue.next(node) {
                None => {
                    if self.tail == Some(node) {
                        // compare-and-swap the tail from this node to nil: nobody is waiting
                        self.tail = None;
                        queue.drop("tail");
                        queue.free(node);
                    } else if self.m.threads[i].phase == "release" {
                        // someone has swapped the tail but not linked yet
                        self.m.threads[i].phase = "handing over";
                        self.m.show(i, "handoff", "frontier");
                        let name = &self.m.names[i];
                        self.m.t.note(format!(
                            "{name} finds no successor linked, but the tail is no longer its node: a thread is between its swap and its link. {name} must wait for it"
                        ));
                        return;
                    } else {
                        self.m.spin(i);
                        return;
                    }
                }
                Some(next) => {
                    queue.set_value(next, 0); // hand the lock straight to the next thread in the queue
                    queue.free(node);
                }
            }
            self.m.threads[i].node = None;
        }
        self.m.finish_round(i);
    }
}

impl Simulated for Lock {
    fn machine(&mut self) -> &mut Machine {
        &mut self.m
    }

    fn step(&mut self, i: usize) {
        let phase = self.m.threads[i].phase;
        if phase == "critical" {
            let th = &mut self.m.threads[i];
            th.left -= 1;
            if th.left == 0 {
                th.phase = "release";
            }
        } else if phase == "release" || phase == "handing over" {
            self.release(i);
        } else if self.kind == "tas" {
            self.test_and_set(i);
        } else if self.kind == "ticket" {
            self.ticket(i);
        } else {
            self.mcs(i);
        }
    }
}

fn rcu_names(input: &Json) -> Vec<String> {
    let mut names = vec!["writer".to_string()];
    for k in 1..input["threads"].as_i64() {
        names.push(format!("reader {k}"));
    }
    names
}

/// One writer (thread 0) and some readers sharing a pointer to the current version of the data.
struct Rcu {
    m: Machine,
    grace: bool,
    versions: TracedNodes,
    made: i64,
    current: Node,
    old: Option<Node>,
    copy: Option<Node>,
    freed: Vec<usize>,       // the versions freed, by node number
    waiting_for: Vec<usize>, // readers that may still hold the old version
    reading: Vec<bool>,
    explained: bool, // the grace period has been explained once
}

fn label(node: Node) -> String {
    format!("v{}", node.id() + 1)
}

impl Rcu {
    fn new(input: &Json, t: &Tracer) -> Rcu {
        let m = Machine::new(input, rcu_names(input), &["doing", "finished", "spins", "sees"], t);
        let mut versions = t.nodes("versions", "list");
        let reading = vec![false; m.names.len()];
        let current = versions.create_labelled(1, "v1");
        versions.pointer("current", current);
        Rcu {
            m,
            grace: input["grace"].as_bool(),
            versions,
            made: 1,
            current,
            old: None,
            copy: None,
            freed: Vec::new(),
            waiting_for: Vec::new(),
            reading,
            explained: false,
        }
    }

    fn freed(&self, node: Node) -> bool {
        self.freed.contains(&node.id())
    }

    fn read(&mut self, i: usize) {
        let name = self.m.names[i].clone();
        let phase = self.m.threads[i].phase;
        if phase == "start" {
            // enter a read-side section and load the pointer: no lock, no write
            self.reading[i] = true;
            self.m.threads[i].node = Some(self.current);
            self.versions.pointer(&name, self.current);
            self.m.table.set_text(i, EXTRA, &label(self.current));
            self.m.threads[i].phase = "reading";
            self.m.threads[i].left = self.m.critical;
            self.m.show(i, "reading", "path");
        } else if phase == "reading" {
            let node = self.m.threads[i].node.unwrap();
            if self.freed(node) {
                if self.m.threads[i].shown != "unsafe" {
                    self.m.t.note(format!(
                        "The writer has freed {}, which {name} still holds: it reads memory that may already hold something else",
                        label(node)
                    ));
                }
                self.m.show(i, "unsafe", "rejected");
            } else {
                self.versions.value(node); // a read of the version it holds
            }
            let th = &mut self.m.threads[i];
            th.left -= 1;
            if th.left == 0 {
                th.phase = "leaving";
            }
        } else {
            // leave the read-side section
            self.reading[i] = false;
            if let Some(at) = self.waiting_for.iter().position(|&k| k == i) {
                self.waiting_for.remove(at);
                self.m.t.set("grace period", self.waited());
            }
            self.versions.drop(&name);
            self.m.table.clear(i, EXTRA);
            self.m.finish_round(i);
        }
    }

    fn waiting_names(&self) -> String {
        self.waiting_for.iter().map(|&k| self.m.names[k].as_str()).collect::<Vec<_>>().join(", ")
    }

    fn waited(&self) -> String {
        if self.waiting_for.is_empty() {
            return "over".to_string();
        }
        format!("waiting for {}", self.waiting_names())
    }

    fn write(&mut self, i: usize) {
        let phase = self.m.threads[i].phase;
        if phase == "start" {
            // copy the current version into new memory
            self.made += 1;
            let value = self.versions.value(self.current);
            self.copy = Some(self.versions.create_labelled(value, &format!("v{}", self.made)));
            self.m.show(i, "copying", "frontier");
            self.m.threads[i].phase = "update";
        } else if phase == "update" {
            // change the private copy: no reader can see it yet
            let copy = self.copy.unwrap();
            self.versions.set_value(copy, self.versions.peek(copy) + 1);
            self.m.show(i, "editing", "frontier");
            self.m.threads[i].phase = "publish";
        } else if phase == "publish" {
            // one pointer store makes the copy current
            self.old = Some(self.current);
            self.current = self.copy.unwrap();
            self.versions.pointer("current", self.current);
            self.waiting_for.clear();
            for k in 1..self.m.threads.len() {
                if self.reading[k] {
                    self.waiting_for.push(k);
                }
            }
            if self.grace {
                if !self.waiting_for.is_empty() && !self.explained {
                    self.m.t.note(format!(
                        "{} is published: readers from now on see it. Readers already inside may hold {}, so it must stay until each of them has left",
                        label(self.current),
                        label(self.old.unwrap())
                    ));
                }
                self.m.t.set("grace period", self.waited());
                self.m.threads[i].phase = "waiting";
                self.m.show(i, "waiting", "frontier");
            } else {
                self.m.threads[i].phase = "free";
                self.m.show(i, "freeing", "rejected");
            }
        } else if phase == "waiting" {
            if !self.waiting_for.is_empty() {
                self.m.spin(i);
            } else {
                if !self.explained {
                    self.explained = true;
                    let old = label(self.old.unwrap());
                    self.m.t.note(format!(
                        "Every reader that could have seen {old} has left: the grace period is over and nobody can reach {old} any more"
                    ));
                }
                self.m.threads[i].phase = "free";
                self.m.show(i, "freeing", "frontier");
            }
        } else {
            // free the old version
            let old = self.old.unwrap();
            if !self.waiting_for.is_empty() {
                self.m.t.note(format!(
                    "The writer frees {} while {} may still be reading it",
                    label(old),
                    self.waiting_names()
                ));
            }
            self.freed.push(old.id());
            self.versions.free(old);
            self.old = None;
            self.m.t.set("grace period", Json::Null);
            self.m.finish_round(i);
        }
    }
}

impl Simulated for Rcu {
    fn machine(&mut self) -> &mut Machine {
        &mut self.m
    }

    fn step(&mut self, i: usize) {
        if i == 0 {
            self.write(i);
        } else {
            self.read(i);
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut machine: Box<dyn Simulated> = if input["mechanism"].as_str() == "rcu" {
        t.legend("path", "Reading");
        t.legend("frontier", "Writing");
        t.legend("rejected", "Unsafe");
        t.legend("done", "Finished");
        Box::new(Rcu::new(input, t))
    } else {
        t.legend("path", "Holds the lock");
        t.legend("frontier", "Waiting");
        t.legend("done", "Finished");
        Box::new(Lock::new(input, t))
    };
    machine.simulate(input["schedule"].as_str());
    machine.conclude();
}
