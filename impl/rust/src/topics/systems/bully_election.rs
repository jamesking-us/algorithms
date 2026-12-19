//! Bully leader election: every process has a distinct id, and the live process with the highest id
//! should be coordinator. A process that finds the coordinator gone sends an election message to every
//! process with a higher id. Any of them that is alive answers, which tells the sender to stand aside,
//! and holds an election of its own. A process that hears no answer before its timeout has the highest
//! live id: it becomes coordinator and announces it to everyone below.

use algoviz::prelude::*;

#[derive(Clone, Copy, PartialEq)]
enum State {
    Idle,
    Electing,
    Waiting,
    Coordinator,
    Down,
}

#[derive(Clone, Copy, PartialEq)]
enum Kind {
    Election,
    Answer,
    Announce,
}

const KIND_NAMES: [&str; 3] = ["election", "answer", "coordinator"];

#[derive(Clone, Copy)]
struct Message {
    kind: Kind,
    sender: usize,
    receiver: usize,
    arrives: i64,
}

/// [process, tick it goes down, tick it comes back or -1]
struct Crash {
    process: usize,
    down: i64,
    up: i64,
}

/// [process, tick it finds the coordinator gone]
struct Detection {
    process: usize,
    at: i64,
}

struct Bully<'a> {
    g: &'a TracedGraph,
    t: &'a Tracer,
    prng: Prng,
    delay: i64,   // a message takes 1 .. delay ticks
    timeout: i64, // how long to wait for an answer: at least a round trip, 2 * delay
    n: usize,     // process p has id p + 1
    now: i64,
    state: Vec<State>,
    coordinator: Vec<usize>, // whom each process takes to be coordinator
    deadline: Vec<i64>,
    in_flight: Vec<Message>, // in the order they were sent
}

impl<'a> Bully<'a> {
    fn new(g: &'a TracedGraph, t: &'a Tracer, seed: u64, delay: i64, timeout: i64) -> Bully<'a> {
        let n = g.size();
        for p in 0..n {
            g.set_value(p, n); // everyone starts out following the highest id
        }
        let mut state = vec![State::Idle; n];
        state[n - 1] = State::Coordinator;
        g.mark_node(n - 1, "done");
        Bully {
            g,
            t,
            prng: Prng::new(seed),
            delay,
            timeout,
            n,
            now: 0,
            state,
            coordinator: vec![n - 1; n],
            deadline: vec![-1; n],
            in_flight: Vec::new(),
        }
    }

    /// One unit of time: crashes and restarts, then processes that notice the coordinator is gone, then
    /// messages that arrive, then timers that run out.
    fn tick(&mut self, crashes: &[Crash], detections: &[Detection]) {
        self.now += 1;
        if self.busy(crashes, detections) {
            self.t.set("time", self.now);
        }
        for crash in crashes {
            if crash.down == self.now {
                self.state[crash.process] = State::Down;
                self.deadline[crash.process] = -1;
                self.g.mark_node(crash.process, "rejected");
                self.t.note(format!("{} crashes", self.g.label(crash.process)));
            } else if crash.up == self.now {
                self.t.note(format!("{} restarts and holds an election at once", self.g.label(crash.process)));
                self.start_election(crash.process);
            }
        }
        for detection in detections {
            if detection.at == self.now && self.state[detection.process] == State::Idle {
                self.t.note(format!(
                    "{} gets no reply from coordinator {} and starts an election",
                    self.g.label(detection.process),
                    self.g.label(self.coordinator[detection.process])
                ));
                self.start_election(detection.process);
            }
        }
        let (arriving, later): (Vec<Message>, Vec<Message>) =
            self.in_flight.iter().partition(|m| m.arrives == self.now);
        self.in_flight = later;
        for m in &arriving {
            self.deliver(m);
        }
        for p in 0..self.n {
            if self.deadline[p] != self.now {
                continue;
            }
            if self.state[p] == State::Electing {
                self.t.note(format!(
                    "No answer reached {} within {} ticks: no live process outranks it, so it is coordinator",
                    self.g.label(p),
                    self.timeout
                ));
                self.become_coordinator(p);
            } else if self.state[p] == State::Waiting {
                self.t.note(format!(
                    "{} was answered but never told who won: the process above it must have failed, so it starts again",
                    self.g.label(p)
                ));
                self.start_election(p);
            }
        }
    }

    fn send(&mut self, kind: Kind, sender: usize, receiver: usize) {
        let arrives = self.now + 1 + self.prng.next_int(self.delay);
        self.in_flight.push(Message { kind, sender, receiver, arrives });
        self.g.label_edge(sender, receiver, KIND_NAMES[kind as usize]);
    }

    /// Label the link between u and v with the oldest message still on it, if any.
    fn show_link(&self, u: usize, v: usize) {
        for m in &self.in_flight {
            if (m.sender == u && m.receiver == v) || (m.sender == v && m.receiver == u) {
                self.g.label_edge(u, v, KIND_NAMES[m.kind as usize]);
                return;
            }
        }
        self.g.clear_edge_label(u, v);
    }

    /// Challenge every process with a higher id, and wait for an answer.
    fn start_election(&mut self, p: usize) {
        self.state[p] = State::Electing;
        self.g.mark_node(p, "frontier");
        self.deadline[p] = self.now + self.timeout;
        for q in p + 1..self.n {
            self.send(Kind::Election, p, q);
        }
    }

    fn become_coordinator(&mut self, p: usize) {
        self.state[p] = State::Coordinator;
        self.deadline[p] = -1;
        self.coordinator[p] = p;
        self.g.mark_node(p, "done");
        self.g.set_value(p, p + 1);
        for q in 0..p {
            self.send(Kind::Announce, p, q);
        }
    }

    fn deliver(&mut self, m: &Message) {
        self.show_link(m.sender, m.receiver);
        let r = m.receiver;
        if self.state[r] == State::Down {
            return; // lost: nobody is listening
        }
        self.g.inspect(m.sender, r);
        if m.kind == Kind::Election {
            self.send(Kind::Answer, r, m.sender); // "I am alive and outrank you"
            if self.state[r] == State::Idle || self.state[r] == State::Coordinator {
                self.start_election(r);
            }
        } else if m.kind == Kind::Answer {
            if self.state[r] == State::Electing {
                self.state[r] = State::Waiting; // someone higher is alive: wait for its announcement
                self.g.mark_node(r, "visited");
                self.deadline[r] = self.now + 2 * self.timeout; // the winner's own timeout and a round trip
            }
        } else {
            if m.sender < r {
                if self.state[r] == State::Idle || self.state[r] == State::Coordinator {
                    self.t.note(format!(
                        "{} claims to be coordinator, but {} has a higher id and challenges it",
                        self.g.label(m.sender),
                        self.g.label(r)
                    ));
                    self.start_election(r);
                }
                return;
            }
            self.state[r] = State::Idle;
            self.deadline[r] = -1;
            self.coordinator[r] = m.sender;
            self.g.mark_node(r, "idle");
            self.g.set_value(r, m.sender + 1);
        }
    }

    /// Is there anything to see at this tick: a message arriving, a timer firing, a crash?
    fn busy(&self, crashes: &[Crash], detections: &[Detection]) -> bool {
        self.in_flight.iter().any(|m| m.arrives == self.now)
            || self.deadline.contains(&self.now)
            || crashes.iter().any(|crash| crash.down == self.now || crash.up == self.now)
            || detections.iter().any(|detection| detection.at == self.now)
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Electing");
    t.legend("visited", "Outranked");
    t.legend("done", "Coordinator");
    t.legend("rejected", "Down");
    let g = t.graph("processes", &input["graph"]);
    let crashes: Vec<Crash> = input["crashes"]
        .as_array()
        .iter()
        .map(|c| Crash { process: c[0].as_usize(), down: c[1].as_i64(), up: c[2].as_i64() })
        .collect();
    let detections: Vec<Detection> = input["detections"]
        .as_array()
        .iter()
        .map(|d| Detection { process: d[0].as_usize(), at: d[1].as_i64() })
        .collect();
    let mut bully = Bully::new(&g, t, input["seed"].as_u64(), input["delay"].as_i64(), input["timeout"].as_i64());
    let ticks = input["ticks"].as_i64();
    for _ in 0..ticks {
        bully.tick(&crashes, &detections);
    }
}
