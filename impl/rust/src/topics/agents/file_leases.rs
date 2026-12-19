//! File leases with heartbeats: before editing a file an agent claims a lease on it. A lease has an owner
//! and an expiry time; the owner pushes the expiry back with a heartbeat, and anyone else who wants the
//! file waits. A lease that is not renewed expires and passes to the next in line, so a crashed owner
//! cannot block the file for ever. Every grant also raises the file's fencing number, and a write must
//! carry the number of the grant it was made under: a write from an owner whose lease has since been given
//! to another carries an old number and is rejected. The agents are a script of timed actions.

use algoviz::prelude::*;

const OWNER: usize = 0; // the columns of the files table
const EXPIRES: usize = 1;
const FENCING: usize = 2;
const CONTENT: usize = 3;

type Table = Vec<Vec<i64>>; // one row per agent, one entry per file

/// The lease service and the file store behind it.
struct Leases {
    files: TracedGrid,
    timeline: TracedGrid,
    t: Tracer,
    agents: Vec<String>,
    names: Vec<String>,
    rows: Vec<Vec<Option<usize>>>,
    ttl: i64,
    fencing: bool,
    owner: Vec<Option<usize>>,
    expires: Vec<i64>,
    grants: Vec<i64>, // the file's fencing number: how many times it has been granted
    content: Vec<i64>,
    waiting: Vec<Vec<usize>>,
    // What each agent believes about each file: that it holds the lease, under which grant, and what the
    // file contained when it last read or wrote it.
    believes: Vec<Vec<bool>>,
    token: Table,
    copy: Table,
    lost_updates: i64,
}

impl Leases {
    /// `rows[agent][file]` is that pair's row of the timeline. A lease lasts `ttl` without a heartbeat;
    /// `fencing` says whether the store checks the fencing number of a write.
    fn new(
        views: (TracedGrid, TracedGrid, &Tracer),
        agents: Vec<String>,
        names: Vec<String>,
        content: Vec<i64>,
        rows: Vec<Vec<Option<usize>>>,
        ttl: i64,
        fencing: bool,
    ) -> Leases {
        let (files, timeline, t) = views;
        let (a, f) = (agents.len(), names.len());
        Leases {
            files,
            timeline,
            t: t.clone(),
            agents,
            names,
            rows,
            ttl,
            fencing,
            owner: vec![None; f],
            expires: vec![0; f],
            grants: vec![0; f],
            content,
            waiting: vec![Vec::new(); f],
            believes: vec![vec![false; f]; a],
            token: vec![vec![0; f]; a],
            copy: vec![vec![0; f]; a],
            lost_updates: 0,
        }
    }

    /// Take back every lease whose time ran out at or before `now`, and pass each on at that time.
    fn expire(&mut self, now: i64) {
        for file in 0..self.names.len() {
            while let Some(late) = self.owner[file] {
                if self.expires[file] > now {
                    break;
                }
                let at = self.expires[file];
                self.t.set("time", at);
                self.show(late, file, at, "exp", "visited");
                self.pass_on(file, at);
                let heir = match self.owner[file] {
                    Some(owner) => format!("it passes to {}, who was waiting", self.agents[owner]),
                    None => "the file is free".to_string(),
                };
                self.t.note(format!(
                    "No heartbeat from {}: its lease on {} runs out at time {at} and {heir}",
                    self.agents[late], self.names[file]
                ));
            }
        }
    }

    fn claim(&mut self, agent: usize, file: usize, now: i64) {
        match self.owner[file] {
            None => self.grant(agent, file, now),
            Some(owner) if owner == agent => self.renew(agent, file, now),
            Some(_) => {
                self.believes[agent][file] = false; // it can see that someone else holds the lease
                if !self.waiting[file].contains(&agent) {
                    self.waiting[file].push(agent);
                }
                self.show(agent, file, now, "wait", "frontier");
            }
        }
    }

    /// A heartbeat: the owner says it is still alive, and the expiry moves back.
    fn renew(&mut self, agent: usize, file: usize, now: i64) {
        if self.owner[file] != Some(agent) {
            self.believes[agent][file] = false;
            self.show(agent, file, now, "hb", "rejected");
            return;
        }
        self.expires[file] = now + self.ttl;
        self.files.set(file, EXPIRES, self.expires[file]);
        self.show(agent, file, now, "hb", "");
    }

    /// The agent adds `add` to its copy of the file and writes the result. Return whether the store took
    /// the write.
    fn write(&mut self, agent: usize, file: usize, now: i64, add: i64) -> bool {
        let (a, f) = (agent, file);
        if !self.believes[a][f] {
            // an agent that knows it has no lease does not write
            self.show(agent, file, now, "skip", "");
            return false;
        }
        if self.fencing && self.token[a][f] < self.grants[f] {
            self.believes[a][f] = false;
            self.show(agent, file, now, "wr", "rejected");
            self.t.note(format!(
                "{} writes under grant {}, but {} is at grant {}: the store rejects the stale write",
                self.agents[a], self.token[a][f], self.names[f], self.grants[f]
            ));
            return false;
        }
        let value = self.copy[a][f] + add;
        let overwritten = self.content[f] != self.copy[a][f]; // someone wrote since this agent read
        self.content[f] = value;
        self.copy[a][f] = value;
        self.files.set(file, CONTENT, value);
        self.show(agent, file, now, "wr", "done");
        if overwritten {
            self.lost_updates += 1;
            self.files.mark(file, CONTENT, "target");
            self.t.note(format!(
                "{} still believes it holds the lease and writes over a newer version of {}: the other agent's \
                 update is lost",
                self.agents[a], self.names[f]
            ));
        }
        true
    }

    fn release(&mut self, agent: usize, file: usize, now: i64) {
        self.believes[agent][file] = false;
        self.show(agent, file, now, "rel", "");
        if self.owner[file] == Some(agent) {
            self.pass_on(file, now);
        }
    }

    fn show(&mut self, agent: usize, file: usize, time: i64, text: &str, state: &str) {
        let row = self.rows[agent][file].expect("an agent and a file the script never pairs");
        self.timeline.set_text(row, time, text);
        if !state.is_empty() {
            self.timeline.mark(row, time, state);
        }
    }

    fn grant(&mut self, agent: usize, file: usize, now: i64) {
        let (a, f) = (agent, file);
        self.owner[f] = Some(agent);
        self.expires[f] = now + self.ttl;
        self.grants[f] += 1;
        self.files.set_text(file, OWNER, &self.agents[a]);
        self.files.set(file, EXPIRES, self.expires[f]);
        self.files.set(file, FENCING, self.grants[f]);
        self.believes[a][f] = true;
        self.token[a][f] = self.grants[f];
        self.copy[a][f] = self.content[f]; // the new owner reads the file
        self.show(agent, file, now, "get", "done");
    }

    /// The file is free: the first agent waiting for it, if any, gets the lease.
    fn pass_on(&mut self, file: usize, now: i64) {
        self.owner[file] = None;
        if !self.waiting[file].is_empty() {
            let next = self.waiting[file].remove(0);
            self.grant(next, file, now);
        } else {
            self.files.set_text(file, OWNER, "-");
            self.files.clear(file, EXPIRES);
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Granted or accepted");
    t.legend("frontier", "Waiting");
    t.legend("visited", "Lease expired");
    t.legend("rejected", "Rejected");
    t.legend("target", "Lost update");
    let agents = input["agents"].as_string_vec();
    let names = input["files"].as_string_vec();
    let content = input["content"].as_i64_vec();
    let until = input["until"].as_i64();
    // One row of the timeline for every agent and file that meet in the script, in order of appearance.
    let mut rows: Vec<Vec<Option<usize>>> = vec![vec![None; names.len()]; agents.len()];
    let mut labels = Vec::new();
    for event in input["events"].as_array() {
        let agent = event["agent"].as_usize();
        let file = event["file"].as_usize();
        if rows[agent][file].is_none() {
            rows[agent][file] = Some(labels.len());
            labels.push(format!("{}: {}", agents[agent], names[file]));
        }
    }
    let times: Vec<String> = (0..=until).map(|time| time.to_string()).collect();
    let mut files = t.table("files", &names, &["owner", "expires", "fencing", "content"]);
    let timeline = t.table("timeline", &labels, &times);
    for (file, &value) in content.iter().enumerate().take(names.len()) {
        files.set_text(file, OWNER, "-");
        files.set(file, FENCING, 0);
        files.set(file, CONTENT, value);
    }
    let mut leases = Leases::new(
        (files, timeline, t),
        agents,
        names,
        content,
        rows,
        input["ttl"].as_i64(),
        input["fencing"].as_bool(),
    );
    for event in input["events"].as_array() {
        let now = event["time"].as_i64();
        leases.expire(now);
        t.set("time", now);
        let agent = event["agent"].as_usize();
        let file = event["file"].as_usize();
        let action = event["action"].as_str();
        if action == "claim" {
            leases.claim(agent, file, now);
        } else if action == "renew" {
            leases.renew(agent, file, now);
        } else if action == "write" {
            leases.write(agent, file, now, event["add"].as_i64());
        } else {
            leases.release(agent, file, now);
        }
    }
    leases.expire(until);
    t.set("time", until);
    if leases.lost_updates > 0 {
        t.note(format!(
            "Without a fencing check {}{} lost: an expired lease stopped nobody from writing",
            leases.lost_updates,
            if leases.lost_updates == 1 { " update was" } else { " updates were" }
        ));
    } else {
        t.note("No update was lost: every write that was taken built on the newest version of its file");
    }
}
