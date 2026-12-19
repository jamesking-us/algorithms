//! Chandy-Lamport snapshot: record a consistent global state of processes that keep passing messages
//! over FIFO channels, without stopping them. The initiator records its own state and sends a marker on
//! every outgoing channel. A process that receives its first marker records its state, sends markers on
//! all its outgoing channels, and starts recording what arrives on its other incoming channels; each
//! channel's recording stops when the marker comes down it. What a channel recorded is what was in
//! flight across the cut.

use std::collections::VecDeque;

use algoviz::prelude::*;

const MARKER: i64 = -1; // a message is a number of tokens, or the marker
const RECORDED: usize = 0; // the column of the snapshot table

#[derive(Clone, Copy)]
struct Channel {
    u: usize, // channel c runs from process u to process v
    v: usize,
}

fn channels_of(g: &TracedGraph) -> Vec<Channel> {
    g.edges().iter().map(|e| Channel { u: e.u, v: e.v }).collect()
}

fn row_labels(g: &TracedGraph, channels: &[Channel]) -> Vec<String> {
    let mut out: Vec<String> = (0..g.size()).map(|p| g.label(p).to_string()).collect();
    for c in channels {
        out.push(format!("{} to {}", g.label(c.u), g.label(c.v)));
    }
    out
}

struct Snapshot<'a> {
    g: &'a TracedGraph,
    t: &'a Tracer,
    n: usize,
    tokens: Vec<i64>,
    channels: Vec<Channel>,
    queue: Vec<VecDeque<i64>>, // oldest message first
    state_recorded: Vec<bool>,
    recording: Vec<bool>,
    snapshot: TracedGrid,
}

impl<'a> Snapshot<'a> {
    fn new(g: &'a TracedGraph, t: &'a Tracer, tokens: &[i64]) -> Snapshot<'a> {
        let n = g.size();
        let channels = channels_of(g);
        let snapshot = t.table("snapshot", &row_labels(g, &channels), &["recorded"]);
        let mut total = 0;
        for p in 0..n {
            g.set_value(p, tokens[p]);
            total += tokens[p];
        }
        t.set("tokens", total);
        let count = channels.len();
        Snapshot {
            g,
            t,
            n,
            tokens: tokens.to_vec(),
            channels,
            queue: vec![VecDeque::new(); count],
            state_recorded: vec![false; n],
            recording: vec![false; count],
            snapshot,
        }
    }

    fn channel(&self, u: usize, v: usize) -> usize {
        self.channels.iter().position(|c| c.u == u && c.v == v).unwrap()
    }

    /// Process p sends some of its tokens to q.
    fn transfer(&mut self, p: usize, q: usize, amount: i64) {
        self.tokens[p] -= amount;
        self.g.set_value(p, self.tokens[p]);
        self.send(p, q, amount);
    }

    /// Process p records its own state, sends a marker on every outgoing channel and starts recording
    /// every incoming channel except `via`, the one its first marker came down (None for the initiator).
    fn record_state(&mut self, p: usize, via: Option<usize>) {
        self.state_recorded[p] = true;
        self.snapshot.set(p, RECORDED, self.tokens[p]);
        self.g.mark_node(p, "done");
        for c in self.channels.clone() {
            if c.u == p {
                self.send(p, c.v, MARKER);
            }
        }
        for c in 0..self.channels.len() {
            if self.channels[c].v == p && Some(c) != via {
                self.recording[c] = true;
                self.snapshot.set(self.n + c, RECORDED, 0);
                self.g.mark_edge(self.channels[c].u, self.channels[c].v, "frontier");
            }
        }
    }

    /// The oldest message on channel c arrives.
    fn receive(&mut self, c: usize) {
        let u = self.channels[c].u;
        let v = self.channels[c].v;
        let message = self.queue[c].pop_front().unwrap();
        self.g.inspect(u, v);
        self.show(c);
        if message == MARKER {
            if !self.state_recorded[v] {
                self.t.note(format!(
                    "{} gets its first marker, from {}: it records its {} tokens, and the channel from {} as empty",
                    self.g.label(v),
                    self.g.label(u),
                    self.tokens[v],
                    self.g.label(u)
                ));
                self.snapshot.set(self.n + c, RECORDED, 0);
                self.finish_channel(c);
                self.record_state(v, Some(c));
            } else {
                self.recording[c] = false;
                self.finish_channel(c);
            }
            return;
        }
        self.tokens[v] += message;
        self.g.set_value(v, self.tokens[v]);
        if self.recording[c] {
            // sent before u recorded its state, received after v recorded its own
            let recorded = self.snapshot.get(self.n + c, RECORDED);
            self.snapshot.set(self.n + c, RECORDED, recorded + message);
            self.t.note(format!(
                "This message of {message} was in flight across the cut: it goes into the record of the channel from {} to {}",
                self.g.label(u),
                self.g.label(v)
            ));
        }
    }

    /// Deliver everything still in the channels, a message from each in turn, so every marker arrives.
    fn drain(&mut self) {
        while self.queue.iter().any(|q| !q.is_empty()) {
            for c in 0..self.channels.len() {
                if !self.queue[c].is_empty() {
                    self.receive(c);
                }
            }
        }
    }

    /// Label a channel with what is in it, the next message to arrive first; M is a marker.
    fn show(&self, c: usize) {
        let ch = self.channels[c];
        if self.queue[c].is_empty() {
            self.g.clear_edge_label(ch.u, ch.v);
            return;
        }
        let text: Vec<String> =
            self.queue[c].iter().map(|&m| if m == MARKER { "M".to_string() } else { m.to_string() }).collect();
        self.g.label_edge(ch.u, ch.v, &text.join(" "));
    }

    fn send(&mut self, u: usize, v: usize, message: i64) {
        let c = self.channel(u, v);
        self.queue[c].push_back(message);
        self.show(c);
    }

    fn finish_channel(&self, c: usize) {
        self.g.mark_edge(self.channels[c].u, self.channels[c].v, "done");
        self.snapshot.mark(self.n + c, RECORDED, "done");
    }
}

/// Play the events, then drain the channels. An event is ["send", p, q, k] (p sends k tokens to q),
/// ["receive", p, q] (the oldest message from p to q arrives) or ["snapshot", p] (p starts a snapshot).
fn chandy_lamport(g: &TracedGraph, t: &Tracer, tokens: &[i64], events: &Json) {
    let mut s = Snapshot::new(g, t, tokens);
    for event in events.as_array() {
        let kind = event[0].as_str();
        let p = event[1].as_usize();
        if kind == "send" {
            s.transfer(p, event[2].as_usize(), event[3].as_i64());
        } else if kind == "receive" {
            let c = s.channel(p, event[2].as_usize());
            s.receive(c);
        } else if !s.state_recorded[p] {
            t.note(format!(
                "{} starts a snapshot: it records its {} tokens and sends a marker on each of its outgoing channels",
                g.label(p),
                s.tokens[p]
            ));
            s.record_state(p, None);
        }
    }
    s.drain();
    let mut total = 0;
    for row in 0..s.snapshot.rows() {
        total += s.snapshot.get(row, RECORDED);
    }
    t.set("tokens in snapshot", total);
    t.note(format!(
        "The snapshot holds {total} tokens, as many as the system has always had: no token is counted twice and none is missed"
    ));
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Recording");
    t.legend("done", "Recorded");
    let g = t.graph("processes", &input["graph"]);
    let tokens = input["tokens"].as_i64_vec();
    chandy_lamport(&g, t, &tokens, &input["events"]);
}
