//! Quorum replication: a key is kept on N replicas, a write is acknowledged once W of them have
//! stored it, and a read answers once R of them have replied. Versions are numbered by the one client
//! that writes, so the reader keeps the highest version it hears. When R + W > N every read quorum
//! shares a replica with every write quorum, so a read sees the latest acknowledged write. After
//! answering, the reader writes the newest copy back to any replica that replied with an older one (read
//! repair). While a replica is down, the next node on the ring takes its copy with a hint saying whose it
//! is, and hands it back when the replica returns (a sloppy quorum with hinted handoff).

use algoviz::prelude::*;

// the columns of the replicas table
const VERSION: usize = 0;
const VALUE: usize = 1;
const HINT: usize = 2;

struct Op {
    op: String, // "write", "read", "down" or "up"
    value: i64,
    replies: Vec<usize>, // the nodes that answer, in the order they answer
    node: usize,
}

/// A target of a request: the node, and the replica it stands in for, or None.
type Target = (usize, Option<usize>);

/// The replica a target stands in for, or None if it is on the preference list itself.
fn owner_of(targets: &[Target], node: usize) -> Option<usize> {
    targets.iter().find(|target| target.0 == node).and_then(|target| target.1)
}

fn join(parts: &[String]) -> String {
    parts.join(", ")
}

fn row_labels(g: &TracedGraph, count: usize) -> Vec<String> {
    (0..count).map(|i| g.label(i).to_string()).collect()
}

struct Cluster<'a> {
    g: &'a mut TracedGraph,
    t: &'a Tracer,
    replicas: usize,
    client: usize,
    n: usize,
    r: usize,
    w: usize,
    version: Vec<i64>,
    value: Vec<i64>,
    hint: Vec<Option<usize>>,
    down: Vec<bool>,
    shown: Vec<&'static str>, // the mark each node shows
    labelled: Vec<usize>,     // replicas whose link to the client carries a label
    writes: i64,              // the client numbers its writes: version 1 is the initial value
    acknowledged: i64,        // the version of the latest write that reached W replicas
    table: TracedGrid,
}

impl<'a> Cluster<'a> {
    fn new(g: &'a mut TracedGraph, t: &'a Tracer, n: usize, r: usize, w: usize, initial: i64) -> Cluster<'a> {
        let replicas = g.size() - 1; // nodes 0 .. replicas - 1 form the ring; the last node is the client
        let table = t.table("replicas", &row_labels(g, replicas), &["version", "value", "hint for"]);
        let mut cluster = Cluster {
            g,
            t,
            replicas,
            client: replicas,
            n,
            r,
            w,
            version: vec![0; replicas], // 0: the node holds no copy of the key
            value: vec![0; replicas],
            hint: vec![None; replicas], // the replica a stand-in holds its copy for
            down: vec![false; replicas],
            shown: vec!["idle"; replicas],
            labelled: Vec::new(),
            writes: 0,
            acknowledged: 0,
            table,
        };
        t.set("N", n);
        t.set("R", r);
        t.set("W", w);
        for i in 0..n {
            cluster.store(i, 1, initial); // the key's preference list: the first N nodes on the ring
        }
        cluster.acknowledged = 1;
        cluster.paint();
        cluster
    }

    fn label(&self, node: usize) -> String {
        self.g.label(node).to_string()
    }

    /// Send the new version to every target; the ones in `replies` store it and acknowledge, in that
    /// order. Return whether W acknowledgements came back.
    fn write(&mut self, value: i64, replies: &[usize]) -> bool {
        self.clear_links();
        self.writes += 1;
        let version = self.writes + 1;
        self.t.set("operation", format!("write {value} as version {version}"));
        let targets = self.targets();
        for &(node, stands_for) in &targets {
            self.send(node, &format!("put #{version}"));
            if let Some(owner) = stands_for {
                let owner = self.label(owner);
                self.t.note(format!(
                    "{owner} is down: {} takes its copy, with a hint that it belongs to {owner}",
                    self.label(node)
                ));
            }
        }
        let mut acks = 0;
        for &node in replies {
            let owner = owner_of(&targets, node);
            self.g.inspect(self.client, node);
            self.put(node, owner, version, value);
            self.send(node, "ack");
            acks += 1;
            if acks == self.w {
                self.acknowledged = version;
                self.t.set("acknowledged", version);
                self.t.note(format!("W = {} acknowledged: the client is told the write succeeded", self.w));
            }
        }
        self.paint();
        let lost: Vec<String> =
            targets.iter().filter(|target| !replies.contains(&target.0)).map(|target| self.label(target.0)).collect();
        if lost.len() == 1 {
            self.t.note(format!("The put to {} is lost: it keeps the older version", lost[0]));
        } else if !lost.is_empty() {
            self.t.note(format!("The puts to {} are lost: they keep the older version", join(&lost)));
        }
        if acks == 0 {
            self.t.note(format!("No acknowledgements of W = {}: the write failed", self.w));
        } else if acks < self.w {
            let kept: Vec<String> = replies.iter().map(|&node| self.label(node)).collect();
            self.t.note(format!(
                "Only {acks} of W = {} acknowledged: the client is told the write failed, yet version {version} stays on {} and nothing removes it",
                self.w,
                join(&kept)
            ));
        }
        acks >= self.w
    }

    /// Ask every target; answer with the newest of the first R replies, then repair every replica that
    /// replied with an older version. Return the value read, or -1 if fewer than R replied.
    fn read(&mut self, replies: &[usize]) -> i64 {
        self.clear_links();
        self.t.set("operation", "read");
        let targets = self.targets();
        for target in &targets {
            self.send(target.0, "get");
        }
        let mut answer: i64 = -1;
        let mut best: i64 = -1;
        for (k, &node) in replies.iter().enumerate() {
            self.g.inspect(node, self.client);
            let version = self.table.get(node, VERSION);
            let value = self.table.get(node, VALUE);
            self.send(node, &if version > 0 { format!("#{version} = {value}") } else { "no copy".to_string() });
            if k < self.r && version > best {
                best = version;
                answer = value;
            }
            if k + 1 == self.r {
                self.t.set("read", answer);
                let said =
                    format!("Replies from R = {}: the newest is version {best}, so the read returns {answer}", self.r);
                if best < self.acknowledged {
                    self.t
                        .note(format!("{said}, a stale value, though version {} was acknowledged", self.acknowledged));
                } else {
                    self.t.note(said);
                }
            }
        }
        if replies.len() < self.r {
            self.t.note(format!("Only {} of R = {} replied: the read fails", replies.len(), self.r));
            return -1;
        }
        let mut newest = 0;
        for &node in replies {
            newest = newest.max(self.version[node]);
        }
        let source = replies.iter().copied().find(|&node| self.version[node] == newest);
        for &node in replies {
            if self.version[node] < newest {
                let owner = owner_of(&targets, node);
                self.put(node, owner, newest, self.value[source.unwrap()]);
                self.send(node, &format!("repair #{newest}"));
                self.t.note(format!(
                    "Read repair: {} answered with an older version, so it is sent version {newest}",
                    self.label(node)
                ));
            }
        }
        self.paint();
        answer
    }

    fn fail(&mut self, node: usize) {
        self.clear_links();
        self.down[node] = true;
        self.t.set("operation", format!("{} goes down", self.label(node)));
        self.paint();
    }

    /// The node comes back; every stand-in holding a copy for it hands the copy over and drops it.
    fn recover(&mut self, node: usize) {
        self.clear_links();
        self.down[node] = false;
        self.t.set("operation", format!("{} comes back", self.label(node)));
        for holder in 0..self.replicas {
            if self.hint[holder] != Some(node) {
                continue;
            }
            let linked =
                self.g.edges().iter().any(|e| (e.u == holder && e.v == node) || (e.u == node && e.v == holder));
            if !linked {
                self.g.add_edge(holder, node);
            }
            self.g.label_edge(holder, node, &format!("handoff #{}", self.version[holder]));
            if self.version[holder] > self.version[node] {
                self.store(node, self.version[holder], self.value[holder]);
            }
            self.t.note(format!(
                "Hinted handoff: {} gives {} the copy it kept for it, then deletes its own",
                self.label(holder),
                self.label(node)
            ));
            self.hint[holder] = None;
            self.version[holder] = 0;
            self.value[holder] = 0;
            self.table.clear(holder, VERSION);
            self.table.clear(holder, VALUE);
            self.table.clear(holder, HINT);
            if linked {
                self.g.clear_edge_label(holder, node);
            } else {
                self.g.remove_edge(holder, node);
            }
        }
        self.paint();
    }

    fn store(&mut self, node: usize, version: i64, value: i64) {
        self.version[node] = version;
        self.value[node] = value;
        self.table.set(node, VERSION, version);
        self.table.set(node, VALUE, value);
    }

    /// Store a version on a node unless it has a newer one; a stand-in also records whose copy it is.
    fn put(&mut self, node: usize, owner: Option<usize>, version: i64, value: i64) {
        if version > self.version[node] {
            self.store(node, version, value);
        }
        if let Some(owner) = owner
            && self.hint[node] != Some(owner)
        {
            self.hint[node] = Some(owner);
            let name = self.label(owner);
            self.table.set_text(node, HINT, &name);
        }
    }

    /// Mark every node: down, holding a hinted copy, up to date, stale, or holding nothing.
    fn paint(&mut self) {
        let newest = *self.version.iter().max().unwrap();
        for i in 0..self.replicas {
            let state = if self.down[i] {
                "pivot"
            } else if self.hint[i].is_some() {
                "frontier"
            } else if self.version[i] == 0 {
                "idle"
            } else if self.version[i] == newest {
                "done"
            } else {
                "rejected"
            };
            if state != self.shown[i] {
                self.g.mark_node(i, state);
                self.shown[i] = state;
            }
        }
    }

    fn send(&mut self, node: usize, text: &str) {
        self.g.label_edge(self.client, node, text);
        if !self.labelled.contains(&node) {
            self.labelled.push(node);
        }
    }

    fn clear_links(&mut self) {
        for &node in &self.labelled {
            self.g.clear_edge_label(self.client, node);
        }
        self.labelled.clear();
    }

    /// The first N nodes that are up, walking the ring from the key's home. A node beyond the preference
    /// list stands in for the first replica of the list that is down.
    fn targets(&self) -> Vec<Target> {
        let missing: Vec<usize> = (0..self.n).filter(|&i| self.down[i]).collect();
        let mut chosen = Vec::new();
        let mut next_missing = 0;
        for i in 0..self.replicas {
            if chosen.len() == self.n {
                break;
            }
            if self.down[i] {
                continue;
            }
            if i < self.n {
                chosen.push((i, None));
            } else {
                chosen.push((i, Some(missing[next_missing])));
                next_missing += 1;
            }
        }
        chosen
    }
}

/// Apply the operations in order. Replies name nodes by number.
fn replicate(g: &mut TracedGraph, t: &Tracer, n: usize, r: usize, w: usize, initial: i64, ops: &[Op]) {
    let mut cluster = Cluster::new(g, t, n, r, w, initial);
    for op in ops {
        if op.op == "write" {
            cluster.write(op.value, &op.replies);
        } else if op.op == "read" {
            cluster.read(&op.replies);
        } else if op.op == "down" {
            cluster.fail(op.node);
        } else {
            cluster.recover(op.node);
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Up to date");
    t.legend("rejected", "Stale");
    t.legend("frontier", "Holds a hint");
    t.legend("pivot", "Down");
    let mut g = t.graph("ring", &input["graph"]);
    let index_of = |g: &TracedGraph, name: &str| (0..g.size()).position(|i| g.label(i) == name).unwrap();
    let mut ops = Vec::new();
    for item in input["ops"].as_array() {
        let mut op = Op { op: item["op"].as_str().to_string(), value: 0, replies: Vec::new(), node: 0 };
        if op.op == "write" || op.op == "read" {
            for name in item["replies"].as_array() {
                op.replies.push(index_of(&g, name.as_str()));
            }
            if item.contains("value") {
                op.value = item["value"].as_i64();
            }
        } else {
            op.node = index_of(&g, item["node"].as_str());
        }
        ops.push(op);
    }
    replicate(
        &mut g,
        t,
        input["n"].as_usize(),
        input["r"].as_usize(),
        input["w"].as_usize(),
        input["initial"].as_i64(),
        &ops,
    );
}
