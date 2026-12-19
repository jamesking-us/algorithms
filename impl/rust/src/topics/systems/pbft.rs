//! Practical Byzantine fault tolerance: 3f + 1 replicas agree on the order of client requests even when
//! f of them lie. The primary of the current view assigns the request a sequence number in a pre-prepare.
//! Every backup that accepts it says so to all the others in a prepare; a replica with the pre-prepare and
//! 2f matching prepares is prepared, and says so in a commit. With 2f + 1 matching commits it executes the
//! request. Any two sets of 2f + 1 replicas share an honest one, so two honest replicas can never execute
//! different requests at the same number. If the request is not executed in time, the replicas move to the
//! next view with the next primary (a view change, simplified here).

use algoviz::prelude::*;

// The columns of the log.
const PRE_PREPARE: usize = 0;
const PREPARE_A: usize = 1;
const PREPARE_B: usize = 2;
const COMMIT_A: usize = 3;
const COMMIT_B: usize = 4;
const EXECUTED: usize = 5;
const VIEW_CHANGES: usize = 6;
const DIGESTS: [&str; 2] = ["a", "b"]; // the two client requests waiting; a came first
const NONE: &str = "-";

// Which counts a multicast adds to.
const PREPARES: usize = 0;
const COMMITS: usize = 1;

fn digest_index(digest: &str) -> usize {
    if digest == DIGESTS[0] { 0 } else { 1 }
}

fn join(parts: &[String]) -> String {
    parts.join(", ")
}

fn row_labels(g: &TracedGraph) -> Vec<String> {
    (0..g.size()).map(|i| g.label(i).to_string()).collect()
}

struct Replicas<'a> {
    g: &'a TracedGraph,
    t: &'a Tracer,
    f: i64,
    n: usize,
    tells: Vec<Option<Vec<String>>>,
    log: TracedGrid,
    pre_prepared: Vec<String>,
    counts: [Vec<[i64; 2]>; 2], // prepares and commits
    prepared: Vec<String>,
    executed: Vec<String>,
    labelled: Vec<(usize, usize)>, // links that carry a message label
}

impl<'a> Replicas<'a> {
    /// tells[i] is None for an honest replica, else what faulty i sends each replica.
    fn new(g: &'a TracedGraph, t: &'a Tracer, f: i64, tells: Vec<Option<Vec<String>>>) -> Replicas<'a> {
        let n = tells.len();
        let log = t.table(
            "log",
            &row_labels(g),
            &["pre-prepare", "prepare a", "prepare b", "commit a", "commit b", "executed", "view changes"],
        );
        let replicas = Replicas {
            g,
            t,
            f,
            n,
            tells,
            log,
            pre_prepared: vec![NONE.to_string(); n],
            counts: [vec![[0, 0]; n], vec![[0, 0]; n]],
            prepared: vec![NONE.to_string(); n],
            executed: vec![NONE.to_string(); n],
            labelled: Vec::new(),
        };
        for i in 0..n {
            if replicas.faulty(i) {
                g.mark_node(i, "pivot");
            }
        }
        replicas
    }

    fn size(&self) -> usize {
        self.n
    }

    fn faulty(&self, i: usize) -> bool {
        self.tells[i].is_some()
    }

    fn executed(&self, i: usize) -> &str {
        &self.executed[i]
    }

    /// Pre-prepare, prepare and commit in one view, for sequence number 1.
    #[allow(clippy::int_plus_one)] // reads as the 2f + 1 of the protocol
    fn run_view(&mut self, view: usize, request: &str) {
        let primary = view % self.n;
        self.t.set("view", view);
        self.t.set("primary", self.g.label(primary));
        if !self.faulty(primary) {
            self.g.mark_node(primary, "active");
        }
        // Pre-prepare: the primary proposes a request for sequence number 1.
        self.clear_links();
        if !self.faulty(primary) {
            self.pre_prepared[primary] = request.to_string();
            self.log.set_text(primary, PRE_PREPARE, request);
        }
        for j in 0..self.n {
            if j == primary {
                continue;
            }
            let said = if self.faulty(primary) { self.told(primary, j).to_string() } else { request.to_string() };
            if said == NONE {
                continue;
            }
            self.send(primary, j, &format!("pre-prepare {said}"));
            if !self.faulty(j) {
                self.pre_prepared[j] = said.clone();
                self.log.set_text(j, PRE_PREPARE, &said);
            }
        }
        // Prepare: every backup that has a pre-prepare tells all the others.
        self.clear_links();
        for i in 0..self.n {
            if i == primary {
                continue;
            }
            if self.faulty(i) || self.pre_prepared[i] != NONE {
                let digest = self.pre_prepared[i].clone();
                self.multicast(i, "prepare", &digest, PREPARES, PREPARE_A);
            }
        }
        for j in 0..self.n {
            let digest = self.pre_prepared[j].clone();
            if !self.faulty(j) && digest != NONE && self.counts[PREPARES][j][digest_index(&digest)] >= 2 * self.f {
                self.prepared[j] = digest;
                self.g.mark_node(j, "frontier");
            }
        }
        let needs = format!("the pre-prepare and 2f = {} matching prepares", 2 * self.f);
        self.summarise(&self.prepared, "prepared", &needs);
        // Commit: every prepared replica tells all the others; 2f + 1 matching commits let it execute.
        self.clear_links();
        for i in 0..self.n {
            if self.faulty(i) || self.prepared[i] != NONE {
                let digest = self.prepared[i].clone();
                self.multicast(i, "commit", &digest, COMMITS, COMMIT_A);
            }
        }
        for j in 0..self.n {
            let digest = self.prepared[j].clone();
            if !self.faulty(j)
                && digest != NONE
                && self.executed[j] == NONE
                && self.counts[COMMITS][j][digest_index(&digest)] >= 2 * self.f + 1
            {
                self.executed[j] = digest.clone();
                self.log.set_text(j, EXECUTED, &digest);
                self.g.mark_node(j, "done");
            }
        }
        let needs = format!("2f + 1 = {} matching commits", 2 * self.f + 1);
        self.summarise(&self.executed, "executed", &needs);
    }

    /// Every replica that executed replies to the client, which accepts a result once f + 1 replies
    /// match. Return the result, or "-".
    fn reply(&self) -> String {
        let mut votes = [0i64; 2];
        let mut result = NONE.to_string();
        for i in 0..self.n {
            if self.faulty(i) || self.executed(i) == NONE {
                continue;
            }
            let d = digest_index(self.executed(i));
            votes[d] += 1;
            self.t.set("replies", format!("a: {}, b: {}", votes[0], votes[1]));
            if votes[d] == self.f + 1 && result == NONE {
                result = self.executed(i).to_string();
                self.t.set("client accepts", &result);
            }
        }
        result
    }

    /// The honest replicas that have not executed ask the next primary to take over. With 2f + 1 such
    /// messages it starts the next view and re-proposes a request any of them had prepared, or else the
    /// oldest waiting request. Return that request, or "-" if the view change stalls.
    fn view_change(&mut self, view: usize) -> String {
        self.clear_links();
        let primary = (view + 1) % self.n;
        let mut votes = 0;
        let mut carried = NONE.to_string();
        for i in 0..self.n {
            if self.faulty(i) || self.executed(i) != NONE {
                continue;
            }
            if i != primary {
                self.send(i, primary, &format!("view-change {}", view + 1));
            }
            if carried == NONE {
                carried = self.prepared[i].clone();
            }
            if !self.faulty(primary) {
                votes += 1;
                self.log.set(primary, VIEW_CHANGES, votes);
            }
        }
        if self.faulty(primary) {
            self.t.note(format!(
                "{}, the next primary, is faulty and ignores the view change: it stalls",
                self.g.label(primary)
            ));
            return NONE.to_string();
        }
        if votes < 2 * self.f + 1 {
            self.t.note(format!(
                "Only {votes} view-change messages reach {}, fewer than 2f + 1 = {}: the view change stalls",
                self.g.label(primary),
                2 * self.f + 1
            ));
            return NONE.to_string();
        }
        let request = if carried != NONE { carried } else { DIGESTS[0].to_string() };
        self.t.note(format!(
            "{} has 2f + 1 = {} view-change messages: it becomes primary of view {} and proposes {request} again",
            self.g.label(primary),
            2 * self.f + 1,
            view + 1
        ));
        // Everything logged in the old view is dropped; the new view starts clean.
        for j in 0..self.n {
            if self.faulty(j) {
                continue;
            }
            for column in [PRE_PREPARE, PREPARE_A, PREPARE_B, COMMIT_A, COMMIT_B] {
                self.log.clear(j, column);
            }
            self.pre_prepared[j] = NONE.to_string();
            self.counts[PREPARES][j] = [0, 0];
            self.counts[COMMITS][j] = [0, 0];
            self.prepared[j] = NONE.to_string();
            if self.executed[j] == NONE {
                self.g.mark_node(j, "idle");
            }
        }
        request
    }

    fn told(&self, i: usize, j: usize) -> &str {
        &self.tells[i].as_ref().unwrap()[j]
    }

    fn send(&mut self, i: usize, j: usize, text: &str) {
        self.g.label_edge(i, j, text);
        if self.labelled.iter().any(|&(a, b)| (a == i && b == j) || (a == j && b == i)) {
            return;
        }
        self.labelled.push((i, j));
    }

    fn clear_links(&mut self) {
        for &(a, b) in &self.labelled {
            self.g.clear_edge_label(a, b);
        }
        self.labelled.clear();
    }

    /// Replica j logs one more message for the digest; return how many it now has.
    fn count(&mut self, which: usize, column: usize, j: usize, digest: &str) -> i64 {
        let d = digest_index(digest);
        let c = &mut self.counts[which][j][d];
        *c += 1;
        let c = *c;
        self.log.set(j, column + d, c);
        c
    }

    /// Replica i sends a prepare or commit to every other replica: an honest one sends the same digest to
    /// all and logs its own, a faulty one sends whatever its script says.
    fn multicast(&mut self, i: usize, kind: &str, digest: &str, which: usize, column: usize) {
        if !self.faulty(i) {
            self.count(which, column, i, digest);
        }
        for j in 0..self.n {
            if j == i {
                continue;
            }
            let said = if self.faulty(i) { self.told(i, j).to_string() } else { digest.to_string() };
            if said == NONE {
                continue;
            }
            self.send(i, j, &format!("{kind} {said}"));
            if !self.faulty(j) {
                self.count(which, column, j, &said);
            }
        }
    }

    /// Say which honest replicas reached a step, and with which request.
    fn summarise(&self, outcome: &[String], verb: &str, needs: &str) {
        let mut said = false;
        for digest in DIGESTS {
            let names: Vec<String> = (0..self.n)
                .filter(|&j| !self.faulty(j) && outcome[j] == digest)
                .map(|j| self.g.label(j).to_string())
                .collect();
            if !names.is_empty() {
                self.t.note(format!(
                    "{} {verb} {digest}: {}{needs}",
                    join(&names),
                    if names.len() == 1 { "it has " } else { "each has " }
                ));
                said = true;
            }
        }
        if !said {
            self.t.note(format!("No honest replica has {needs} for one request: none has {verb} anything"));
        }
    }
}

/// Order one request. Return what each replica executed ("-" for none, and for every faulty one).
fn pbft(g: &TracedGraph, t: &Tracer, f: i64, tells: Vec<Option<Vec<String>>>) -> Vec<String> {
    let mut replicas = Replicas::new(g, t, f, tells);
    let mut request = DIGESTS[0].to_string();
    let mut view = 0;
    loop {
        replicas.run_view(view, &request);
        replicas.reply();
        let mut honest = 0;
        let mut done = 0;
        for i in 0..replicas.size() {
            if replicas.faulty(i) {
                continue;
            }
            honest += 1;
            if replicas.executed(i) != NONE {
                done += 1;
            }
        }
        if done == honest {
            break;
        }
        if view == replicas.size() - 1 {
            t.note("Every replica has had a turn as primary: give up");
            break;
        }
        t.note(format!(
            "Some honest replicas have not executed anything when their timers expire: they ask for view {}",
            view + 1
        ));
        request = replicas.view_change(view);
        if request == NONE {
            break;
        }
        view += 1;
    }
    let mut executed = Vec::new();
    let mut saw_a = false;
    let mut saw_b = false;
    for i in 0..replicas.size() {
        executed.push(replicas.executed(i).to_string());
        if !replicas.faulty(i) && replicas.executed(i) == DIGESTS[0] {
            saw_a = true;
        }
        if !replicas.faulty(i) && replicas.executed(i) == DIGESTS[1] {
            saw_b = true;
        }
    }
    if saw_a && saw_b {
        t.note(
            "Honest replicas executed different requests at the same sequence number: with more than f faulty replicas the quorums no longer overlap in an honest one",
        );
    }
    executed
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "Primary");
    t.legend("frontier", "Prepared");
    t.legend("done", "Executed");
    t.legend("pivot", "Byzantine");
    let g = t.graph("replicas", &input["graph"]);
    let mut tells: Vec<Option<Vec<String>>> = vec![None; g.size()];
    for liar in input["faulty"].as_array() {
        for i in 0..g.size() {
            if g.label(i) != liar["replica"].as_str() {
                continue;
            }
            tells[i] = Some(liar["tells"].as_string_vec());
        }
    }
    pbft(&g, t, input["f"].as_i64(), tells);
}
