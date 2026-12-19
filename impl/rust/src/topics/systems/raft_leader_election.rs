//! Raft leader election: servers count time in terms. A follower that hears nothing from a leader
//! for a randomized timeout becomes a candidate for the next term, votes for itself and asks the
//! others for their votes. Each server votes at most once per term, so at most one candidate can win
//! a majority; the winner sends heartbeats that keep the others from starting elections. If the vote
//! splits, the candidates time out again, at different random moments, and the next term decides.

use algoviz::prelude::*;

#[derive(Clone, Copy, PartialEq)]
enum Role {
    Follower,
    Candidate,
    Leader,
    Down,
}

const VOTED_FOR: usize = 0; // the columns of the servers table
const VOTES: usize = 1;
const TIMEOUT: usize = 2;

#[derive(Clone, Copy, PartialEq)]
enum Kind {
    Request,
    Vote,
    Heartbeat,
}

#[derive(Clone, Copy)]
struct Message {
    kind: Kind,
    sender: usize,
    receiver: usize,
    term: i64,
    granted: bool,
    arrives: i64,
}

/// [server, tick it goes down, tick it comes back]
struct Crash {
    server: usize,
    down: i64,
    up: i64,
}

fn join(names: &[String]) -> String {
    names.join(", ")
}

struct Raft<'a> {
    g: &'a TracedGraph,
    t: &'a Tracer,
    prng: Prng,
    timeout: i64, // an election timeout lasts timeout + a random 0 .. spread - 1 ticks
    spread: i64,
    heartbeat: i64, // ticks between a leader's heartbeats
    delay: i64,     // a message takes 1 .. delay ticks
    n: usize,
    now: i64,
    term: Vec<i64>,
    role: Vec<Role>,
    voted_for: Vec<Option<usize>>,
    votes: Vec<i64>,
    deadline: Vec<i64>, // when the election timer fires
    next_heartbeat: Vec<i64>,
    in_flight: Vec<Message>, // in the order they were sent
    servers: TracedGrid,
}

impl<'a> Raft<'a> {
    #[allow(clippy::too_many_arguments)]
    fn new(
        g: &'a TracedGraph,
        t: &'a Tracer,
        seed: u64,
        timeout: i64,
        spread: i64,
        heartbeat: i64,
        delay: i64,
    ) -> Raft<'a> {
        let n = g.size();
        let labels: Vec<String> = (0..n).map(|i| g.label(i).to_string()).collect();
        let mut raft = Raft {
            g,
            t,
            prng: Prng::new(seed),
            timeout,
            spread,
            heartbeat,
            delay,
            n,
            now: 0,
            term: vec![0; n],
            role: vec![Role::Follower; n],
            voted_for: vec![None; n],
            votes: vec![0; n],
            deadline: vec![0; n],
            next_heartbeat: vec![0; n],
            in_flight: Vec::new(),
            servers: t.table("servers", &labels, &["voted for", "votes", "timeout"]),
        };
        for i in 0..n {
            g.set_value(i, 0); // every server starts in term 0
            raft.reset_timer(i);
        }
        raft
    }

    /// One unit of time: crashes and restarts, then messages that arrive, then timers that fire, then
    /// heartbeats that are due.
    fn tick(&mut self, crashes: &[Crash]) {
        self.now += 1;
        if self.busy(crashes) {
            self.t.set("time", self.now);
        }
        for crash in crashes {
            let server = crash.server;
            if crash.down == self.now {
                self.role[server] = Role::Down;
                self.g.mark_node(server, "rejected");
                self.servers.clear(server, VOTES);
                self.servers.clear(server, TIMEOUT);
                self.t.note(format!("{} crashes", self.g.label(server)));
            } else if crash.up == self.now {
                self.role[server] = Role::Follower; // it remembers its term and its vote, nothing else
                self.g.mark_node(server, "idle");
                self.reset_timer(server);
                self.t.note(format!("{} restarts as a follower in term {}", self.g.label(server), self.term[server]));
            }
        }
        let (arriving, later): (Vec<Message>, Vec<Message>) =
            self.in_flight.iter().partition(|m| m.arrives == self.now);
        self.in_flight = later;
        for m in &arriving {
            self.deliver(m);
        }
        let mut standing = Vec::new();
        let mut retrying = Vec::new();
        for i in 0..self.n {
            if self.role[i] == Role::Follower && self.deadline[i] == self.now {
                standing.push(self.g.label(i).to_string());
            }
            if self.role[i] == Role::Candidate && self.deadline[i] == self.now {
                retrying.push(self.g.label(i).to_string());
            }
        }
        if standing.len() == 1 {
            self.t.note(format!("{} hears from no leader before its timeout and stands for election", standing[0]));
        } else if !standing.is_empty() {
            self.t
                .note(format!("{} hear from no leader before their timeouts and stand for election", join(&standing)));
        }
        if !retrying.is_empty() {
            self.t
                .note(format!("Split vote: {} won no majority in time and stand again in a new term", join(&retrying)));
        }
        for i in 0..self.n {
            if (self.role[i] == Role::Follower || self.role[i] == Role::Candidate) && self.deadline[i] == self.now {
                self.start_election(i);
            }
        }
        for i in 0..self.n {
            if self.role[i] == Role::Leader && self.next_heartbeat[i] == self.now {
                for j in 0..self.n {
                    if j != i {
                        self.send(Kind::Heartbeat, i, j, false);
                    }
                }
                self.next_heartbeat[i] = self.now + self.heartbeat;
            }
        }
    }

    /// Wait a fresh random time before suspecting the leader is gone.
    fn reset_timer(&mut self, i: usize) {
        self.deadline[i] = self.now + self.timeout + self.prng.next_int(self.spread);
        self.servers.set(i, TIMEOUT, self.deadline[i]);
    }

    fn send(&mut self, kind: Kind, sender: usize, receiver: usize, granted: bool) {
        let arrives = self.now + 1 + self.prng.next_int(self.delay);
        self.in_flight.push(Message { kind, sender, receiver, term: self.term[sender], granted, arrives });
    }

    /// Server i is in a new term and has not voted in it.
    fn forget_vote(&mut self, i: usize) {
        let Some(v) = self.voted_for[i] else {
            return;
        };
        if v != i && self.voted_for[v] != Some(i) {
            self.g.mark_edge(i, v, "idle");
        }
        self.voted_for[i] = None;
        self.servers.clear(i, VOTED_FOR);
    }

    /// A message carries a newer term: adopt it and become a follower.
    fn adopt_term(&mut self, i: usize, term: i64) {
        self.term[i] = term;
        self.g.set_value(i, term);
        self.forget_vote(i);
        if self.role[i] != Role::Follower {
            if self.role[i] == Role::Leader {
                self.reset_timer(i);
            }
            self.role[i] = Role::Follower;
            self.g.mark_node(i, "idle");
            self.servers.clear(i, VOTES);
        }
    }

    fn start_election(&mut self, i: usize) {
        self.term[i] += 1;
        self.g.set_value(i, self.term[i]);
        self.forget_vote(i);
        self.role[i] = Role::Candidate;
        self.g.mark_node(i, "frontier");
        self.voted_for[i] = Some(i); // a candidate votes for itself
        self.servers.set(i, VOTED_FOR, i + 1);
        self.votes[i] = 1;
        self.servers.set(i, VOTES, 1);
        self.reset_timer(i);
        for j in 0..self.n {
            if j != i {
                self.send(Kind::Request, i, j, false);
            }
        }
    }

    fn become_leader(&mut self, i: usize) {
        self.role[i] = Role::Leader;
        self.g.mark_node(i, "done");
        self.servers.clear(i, TIMEOUT); // a leader does not wait for anyone
        self.t.note(format!(
            "{} has {} of {} votes: leader of term {}",
            self.g.label(i),
            self.votes[i],
            self.n,
            self.term[i]
        ));
        self.next_heartbeat[i] = self.now;
    }

    fn deliver(&mut self, m: &Message) {
        let r = m.receiver;
        if self.role[r] == Role::Down {
            return; // lost: nobody is listening
        }
        self.g.inspect(m.sender, r);
        if m.term > self.term[r] {
            self.adopt_term(r, m.term);
        }
        if m.kind == Kind::Request {
            let granted = m.term == self.term[r] && self.voted_for[r].is_none_or(|v| v == m.sender);
            if granted {
                self.voted_for[r] = Some(m.sender);
                self.servers.set(r, VOTED_FOR, m.sender + 1);
                self.g.mark_edge(r, m.sender, "tree");
                self.reset_timer(r);
            }
            self.send(Kind::Vote, r, m.sender, granted);
        } else if m.kind == Kind::Vote {
            if self.role[r] == Role::Candidate && m.term == self.term[r] && m.granted {
                self.votes[r] += 1;
                self.servers.set(r, VOTES, self.votes[r]);
                if 2 * self.votes[r] > self.n as i64 {
                    self.become_leader(r);
                }
            }
        } else if m.term == self.term[r] {
            // a heartbeat from the leader of this term
            if self.role[r] == Role::Candidate {
                self.role[r] = Role::Follower; // someone else won
                self.g.mark_node(r, "idle");
                self.servers.clear(r, VOTES);
            }
            self.reset_timer(r);
        }
    }

    /// Is there anything to see at this tick: a message arriving, a timer firing, a crash?
    fn busy(&self, crashes: &[Crash]) -> bool {
        if self.in_flight.iter().any(|m| m.arrives == self.now) {
            return true;
        }
        for i in 0..self.n {
            if (self.role[i] == Role::Follower || self.role[i] == Role::Candidate) && self.deadline[i] == self.now {
                return true;
            }
        }
        crashes.iter().any(|crash| crash.down == self.now || crash.up == self.now)
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Candidate");
    t.legend("done", "Leader");
    t.legend("rejected", "Down");
    t.legend("tree", "Vote");
    let g = t.graph("cluster", &input["graph"]);
    let crashes: Vec<Crash> = input["crashes"]
        .as_array()
        .iter()
        .map(|crash| Crash { server: crash[0].as_usize(), down: crash[1].as_i64(), up: crash[2].as_i64() })
        .collect();
    let mut raft = Raft::new(
        &g,
        t,
        input["seed"].as_u64(),
        input["timeout"].as_i64(),
        input["spread"].as_i64(),
        input["heartbeat"].as_i64(),
        input["delay"].as_i64(),
    );
    let ticks = input["ticks"].as_i64();
    for _ in 0..ticks {
        raft.tick(&crashes);
    }
}
