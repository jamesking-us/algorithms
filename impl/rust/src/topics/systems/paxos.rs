//! Paxos, single decree: proposers get a majority of acceptors to agree on one value, even when
//! proposals compete and messages are slow. In phase 1 a proposer picks a proposal number and asks the
//! acceptors to promise to ignore anything numbered lower; each promise reports the proposal the acceptor
//! last accepted. With promises from a majority, in phase 2 the proposer asks them to accept its number
//! with a value: the value of the highest-numbered proposal reported, or its own if none was. A value
//! accepted by a majority is chosen, and every later proposal carries it.

use algoviz::prelude::*;

/// What a proposer is doing.
#[derive(Clone, Copy, PartialEq)]
enum Phase {
    Idle,
    Preparing,
    Accepting,
    BackingOff,
    Learned,
}

#[derive(Clone, Copy, PartialEq)]
enum Kind {
    Prepare,
    Promise,
    Accept,
    Accepted,
    Reject,
}

// the columns of the proposers table
const NUMBER: usize = 0;
const PROMISES: usize = 1;
const ACCEPTS: usize = 2;
const VALUE: usize = 3;
// the columns of the acceptors table
const PROMISED: usize = 0;
const ACCEPTED_NUMBER: usize = 1;
const ACCEPTED_VALUE: usize = 2;

#[derive(Clone, Copy)]
struct Message {
    kind: Kind,
    proposer: usize,
    acceptor: usize,
    number: i64, // the proposal it is about
    value: i64,  // the value to accept, or in a promise the value already accepted
    other: i64,  // in a promise, the number already accepted; in a rejection, the number promised
    arrives: i64,
}

impl Message {
    fn text(&self) -> String {
        let n = self.number;
        match self.kind {
            Kind::Prepare => format!("prepare {n}"),
            Kind::Promise => {
                if self.other > 0 {
                    format!("promise {n} [{}: {}]", self.other, self.value)
                } else {
                    format!("promise {n}")
                }
            }
            Kind::Accept => format!("accept {n}: {}", self.value),
            Kind::Accepted => format!("accepted {n}"),
            Kind::Reject => format!("reject {n} < {}", self.other),
        }
    }
}

fn labels(g: &TracedGraph, from: usize, count: usize) -> Vec<String> {
    (0..count).map(|k| g.label(from + k).to_string()).collect()
}

struct Paxos<'a> {
    g: &'a TracedGraph,
    t: &'a Tracer,
    proposers: usize, // nodes 0 .. proposers - 1 propose; the rest accept
    acceptors: usize,
    majority: i64,
    own: Vec<i64>,         // the value each proposer would like chosen
    delays: Vec<Vec<i64>>, // delays[p][a]: ticks a message takes between proposer p and acceptor a
    retry: Vec<i64>,       // ticks a rejected proposer waits before it tries a higher number
    down: Vec<i64>,        // acceptors that have crashed: messages to them are lost
    now: i64,
    phase: Vec<Phase>,
    number: Vec<i64>,
    highest_seen: Vec<i64>, // the highest number it has heard of
    best: Vec<i64>,         // the highest accepted number reported in promises this round
    retry_at: Vec<i64>,
    in_flight: Vec<Message>, // in the order they were sent
    chosen: i64,             // the chosen value once a proposer has learned it; values are positive
    ptable: TracedGrid,
    atable: TracedGrid,
}

impl<'a> Paxos<'a> {
    fn new(
        g: &'a TracedGraph,
        t: &'a Tracer,
        values: Vec<i64>,
        delays: Vec<Vec<i64>>,
        retry: Vec<i64>,
        down: Vec<i64>,
    ) -> Paxos<'a> {
        let proposers = values.len();
        let acceptors = g.size() - proposers;
        let ptable = t.table("proposers", &labels(g, 0, proposers), &["number", "promises", "accepts", "value"]);
        // What each acceptor has promised and accepted; an empty cell reads as 0, nothing yet.
        let atable = t.table("acceptors", &labels(g, proposers, acceptors), &["promised", "accepted", "value"]);
        for &a in &down {
            g.mark_node(proposers + a as usize, "pivot");
        }
        Paxos {
            g,
            t,
            proposers,
            acceptors,
            majority: (acceptors / 2 + 1) as i64,
            own: values,
            delays,
            retry,
            down,
            now: 0,
            phase: vec![Phase::Idle; proposers],
            number: vec![0; proposers],
            highest_seen: vec![0; proposers],
            best: vec![0; proposers],
            retry_at: vec![-1; proposers],
            in_flight: Vec::new(),
            chosen: 0,
            ptable,
            atable,
        }
    }

    /// One unit of time: proposers that start or retry, then messages that arrive.
    fn tick(&mut self, starts: &[i64]) {
        self.now += 1;
        if self.busy(starts) {
            self.t.set("time", self.now);
        }
        for p in 0..self.proposers {
            if starts[p] == self.now || (self.retry_at[p] == self.now && self.phase[p] == Phase::BackingOff) {
                self.prepare(p);
            }
        }
        let (arriving, later): (Vec<Message>, Vec<Message>) =
            self.in_flight.iter().partition(|m| m.arrives == self.now);
        self.in_flight = later;
        for m in &arriving {
            self.deliver(m);
        }
    }

    fn send(&mut self, kind: Kind, p: usize, a: usize, number: i64, value: i64, other: i64) {
        let m = Message { kind, proposer: p, acceptor: a, number, value, other, arrives: self.now + self.delays[p][a] };
        self.in_flight.push(m);
        self.g.label_edge(p, self.proposers + a, &m.text());
    }

    /// Label the link between p and a with the oldest message still on it, if any.
    fn show_link(&self, p: usize, a: usize) {
        for m in &self.in_flight {
            if m.proposer == p && m.acceptor == a {
                self.g.label_edge(p, self.proposers + a, &m.text());
                return;
            }
        }
        self.g.clear_edge_label(p, self.proposers + a);
    }

    /// Phase 1: take a number higher than any seen, and ask every acceptor for a promise.
    fn prepare(&mut self, p: usize) {
        let mut n = p as i64 + 1;
        while n <= self.highest_seen[p] {
            n += self.proposers as i64; // proposer p owns the numbers p + 1, p + 1 + proposers, ...
        }
        self.number[p] = n;
        self.highest_seen[p] = n;
        self.phase[p] = Phase::Preparing;
        self.best[p] = 0;
        self.ptable.set(p, NUMBER, n);
        self.ptable.set(p, PROMISES, 0);
        self.ptable.clear(p, ACCEPTS);
        self.ptable.clear(p, VALUE);
        self.g.mark_node(p, "frontier");
        self.t.note(format!(
            "{} starts proposal {n}: it asks the acceptors to promise to ignore any proposal numbered below {n}",
            self.g.label(p)
        ));
        for a in 0..self.acceptors {
            self.send(Kind::Prepare, p, a, n, 0, 0);
        }
    }

    fn on_prepare(&mut self, m: &Message) {
        let a = m.acceptor;
        let promised = self.atable.get(a, PROMISED);
        if m.number > promised {
            self.atable.set(a, PROMISED, m.number);
            let accepted = self.atable.get(a, ACCEPTED_NUMBER);
            let value = self.atable.get(a, ACCEPTED_VALUE);
            if accepted == 0 {
                self.g.mark_node(self.proposers + a, "visited");
            }
            self.send(Kind::Promise, m.proposer, a, m.number, value, accepted);
        } else {
            self.send(Kind::Reject, m.proposer, a, m.number, 0, promised);
        }
    }

    fn on_promise(&mut self, m: &Message) {
        let p = m.proposer;
        if self.phase[p] != Phase::Preparing || m.number != self.number[p] {
            return; // a late reply to a round it has left
        }
        let promises = self.ptable.get(p, PROMISES) + 1;
        self.ptable.set(p, PROMISES, promises);
        if m.other > self.best[p] {
            // the acceptor had accepted something: remember the highest such
            self.best[p] = m.other;
            self.ptable.set(p, VALUE, m.value);
        }
        if promises < self.majority {
            return;
        }
        // Phase 2: propose the value of the highest-numbered proposal reported, or our own.
        let name = self.g.label(p);
        if self.best[p] == 0 {
            self.ptable.set(p, VALUE, self.own[p]);
            self.t.note(format!(
                "{name} has promises from a majority, and none of them has accepted anything: it may propose its own value, {}",
                self.own[p]
            ));
        } else {
            let reported = self.ptable.value(p, VALUE);
            self.t.note(format!(
                "{name} has promises from a majority. The highest proposal they report as accepted is {} with value {reported}, so {name} must propose {reported}, not a value of its own",
                self.best[p]
            ));
        }
        let value = self.ptable.get(p, VALUE);
        self.phase[p] = Phase::Accepting;
        self.ptable.set(p, ACCEPTS, 0);
        self.g.mark_node(p, "active");
        for a in 0..self.acceptors {
            self.send(Kind::Accept, p, a, self.number[p], value, 0);
        }
    }

    fn on_accept(&mut self, m: &Message) {
        let a = m.acceptor;
        let promised = self.atable.get(a, PROMISED);
        if m.number >= promised {
            self.atable.set(a, PROMISED, m.number);
            self.atable.set(a, ACCEPTED_NUMBER, m.number);
            self.atable.set(a, ACCEPTED_VALUE, m.value);
            self.g.mark_node(self.proposers + a, "path");
            self.send(Kind::Accepted, m.proposer, a, m.number, m.value, 0);
        } else {
            self.send(Kind::Reject, m.proposer, a, m.number, 0, promised);
        }
    }

    fn on_accepted(&mut self, m: &Message) {
        let p = m.proposer;
        if self.phase[p] != Phase::Accepting || m.number != self.number[p] {
            return;
        }
        let accepts = self.ptable.get(p, ACCEPTS) + 1;
        self.ptable.set(p, ACCEPTS, accepts);
        if accepts == self.majority {
            self.phase[p] = Phase::Learned;
            self.g.mark_node(p, "done");
            if self.chosen == 0 {
                self.chosen = m.value;
                self.t.set("chosen", m.value);
                self.t.note(format!(
                    "A majority has accepted proposal {}: the value {} is chosen, and every later proposal will carry it",
                    m.number, m.value
                ));
            } else {
                self.t.note(format!(
                    "A majority has accepted proposal {} too, with the same value {}: {} learns it",
                    m.number,
                    m.value,
                    self.g.label(p)
                ));
            }
        }
    }

    fn on_reject(&mut self, m: &Message) {
        let p = m.proposer;
        self.highest_seen[p] = self.highest_seen[p].max(m.other);
        if (self.phase[p] != Phase::Preparing && self.phase[p] != Phase::Accepting) || m.number != self.number[p] {
            return;
        }
        self.phase[p] = Phase::BackingOff;
        self.retry_at[p] = self.now + self.retry[p];
        self.g.mark_node(p, "rejected");
        self.t.note(format!(
            "{} has promised {}, so it rejects proposal {}: {} gives up this round and tries again in {} ticks",
            self.g.label(self.proposers + m.acceptor),
            m.other,
            m.number,
            self.g.label(p),
            self.retry[p]
        ));
    }

    fn deliver(&mut self, m: &Message) {
        self.show_link(m.proposer, m.acceptor);
        let to_acceptor = m.kind == Kind::Prepare || m.kind == Kind::Accept;
        if to_acceptor && self.down.contains(&(m.acceptor as i64)) {
            return; // lost: the acceptor has crashed
        }
        if to_acceptor {
            self.g.inspect(m.proposer, self.proposers + m.acceptor);
        } else {
            self.g.inspect(self.proposers + m.acceptor, m.proposer);
        }
        match m.kind {
            Kind::Prepare => self.on_prepare(m),
            Kind::Promise => self.on_promise(m),
            Kind::Accept => self.on_accept(m),
            Kind::Accepted => self.on_accepted(m),
            Kind::Reject => self.on_reject(m),
        }
    }

    /// Is there anything to see at this tick: a proposer starting, a message arriving?
    fn busy(&self, starts: &[i64]) -> bool {
        for p in 0..self.proposers {
            if starts[p] == self.now || self.retry_at[p] == self.now {
                return true;
            }
        }
        self.in_flight.iter().any(|m| m.arrives == self.now)
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Preparing");
    t.legend("active", "Accepting");
    t.legend("done", "Learned");
    t.legend("rejected", "Backing off");
    t.legend("visited", "Promised");
    t.legend("path", "Accepted");
    t.legend("pivot", "Down");
    let g = t.graph("cluster", &input["graph"]);
    let delays: Vec<Vec<i64>> = input["delays"].as_array().iter().map(|row| row.as_i64_vec()).collect();
    // Run for the given number of ticks. Proposer p starts at tick starts[p] (never if -1) and would like
    // values[p] chosen.
    let starts = input["starts"].as_i64_vec();
    let mut paxos = Paxos::new(
        &g,
        t,
        input["values"].as_i64_vec(),
        delays,
        input["retry"].as_i64_vec(),
        input["down"].as_i64_vec(),
    );
    let ticks = input["ticks"].as_i64();
    for _ in 0..ticks {
        paxos.tick(&starts);
    }
}
