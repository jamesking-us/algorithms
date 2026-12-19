//! Snapshots and rewind: an agent's workspace of files is kept as a tree whose nodes are never changed
//! once made. Writing a file makes a new leaf and new copies of the directories on the path up to the
//! root, and everything else is shared with the tree before. A snapshot is then just a pointer to a root:
//! taking one before each step costs nothing, rewinding is moving a pointer back, and two attempts can
//! branch from the same snapshot. What a step does outside the workspace, such as sending a message, is
//! not in the tree and no rewind brings it back. The steps are scripted; no agent runs here.

use algoviz::prelude::*;

const FILES: usize = 0; // the columns of the cost table
const COPIED: usize = 1;
const FULL: usize = 2;

/// A file or a directory in one or more versions of the workspace. Never changed once the step that
/// made it is over. Entries are numbered in the order made.
struct Entry {
    name: String,
    version: i64, // of a file's content; 0 for a directory
    is_file: bool,
    children: Vec<usize>, // empty for a file
    made_in: i64,         // the step that made this entry
    node: Node,           // its picture
}

struct FileVersion {
    path: String,
    version: i64,
}

fn split_path(path: &str) -> Vec<String> {
    let mut parts = Vec::new();
    let mut part = String::new();
    for ch in path.chars() {
        if ch == '/' {
            parts.push(part.clone());
            part.clear();
        } else {
            part.push(ch);
        }
    }
    parts.push(part);
    parts
}

struct Workspace {
    nodes: TracedNodes,
    storage: Vec<Entry>, // owns every entry ever made
    all: Vec<usize>,     // every entry that still exists, in the order made
    step: i64,
    fresh: Vec<usize>, // the entries the last step made
    current: usize,
    snapshots: Vec<usize>,
}

impl Workspace {
    fn new(t: &Tracer, spec: &Json) -> Workspace {
        let mut w = Workspace {
            nodes: t.nodes("workspace", "tree"),
            storage: Vec::new(),
            all: Vec::new(),
            step: 0,
            fresh: Vec::new(),
            current: 0,
            snapshots: Vec::new(),
        };
        w.current = w.build(spec);
        w.nodes.pointer("head", w.storage[w.current].node);
        w
    }

    fn entries(&self) -> usize {
        self.all.len()
    }

    fn made_this_step(&self) -> i64 {
        self.fresh.len() as i64
    }

    /// The number of entries in the tree under `entry`: what a full copy would have to make.
    fn count(&self, entry: usize) -> i64 {
        let mut total = 1;
        for &child in &self.storage[entry].children {
            total += self.count(child);
        }
        total
    }

    /// Remember the current tree. Nothing is copied: a snapshot is its root. Returns its number; if
    /// nothing has changed since the last snapshot, that one is returned.
    fn snapshot(&mut self) -> usize {
        for k in 0..self.snapshots.len() {
            if self.snapshots[k] == self.current {
                return k;
            }
        }
        self.snapshots.push(self.current);
        let number = self.snapshots.len() - 1;
        self.nodes.note(self.storage[self.current].node, format!("s{number}"));
        number
    }

    fn begin_step(&mut self) {
        for &entry in &self.fresh {
            self.nodes.mark(self.storage[entry].node, "idle");
        }
        self.fresh.clear();
        self.step += 1;
    }

    /// Give the file at `path` new content, in a new version of the tree.
    fn write(&mut self, path: &[String]) {
        let root = self.write_at(self.current, path, 0);
        if root != self.current {
            self.current = root;
            self.nodes.pointer("head", self.storage[root].node);
        }
    }

    /// Go back to a snapshot: move the pointer. Entries that no snapshot and no current tree reaches any
    /// more are released. Returns how many were.
    fn rewind(&mut self, snapshot: usize) -> i64 {
        self.current = self.snapshots[snapshot];
        self.nodes.pointer("head", self.storage[self.current].node);
        let mut reached = Vec::new();
        for k in 0..self.snapshots.len() {
            self.reach(self.snapshots[k], &mut reached);
        }
        let mut kept = Vec::new();
        let mut released = 0;
        for k in 0..self.all.len() {
            let entry = self.all[k];
            if reached.contains(&entry) {
                kept.push(entry);
            } else {
                self.nodes.free(self.storage[entry].node);
                released += 1;
            }
        }
        let mut still_fresh = Vec::new();
        for &entry in &self.fresh {
            if kept.contains(&entry) {
                still_fresh.push(entry);
            }
        }
        self.all = kept;
        self.fresh = still_fresh;
        released
    }

    /// Every file under `entry` with the version of its content, untraced.
    fn files(&self, entry: usize, path: &str, found: &mut Vec<FileVersion>) {
        let e = &self.storage[entry];
        if e.is_file {
            found.push(FileVersion { path: path.to_string(), version: e.version });
            return;
        }
        for &child in &e.children {
            let name = &self.storage[child].name;
            let sub = if path.is_empty() { name.clone() } else { format!("{path}/{name}") };
            self.files(child, &sub, found);
        }
    }

    fn make(&mut self, name: &str, version: i64, is_file: bool, children: Vec<usize>) -> usize {
        let node = self.nodes.create_labelled(version, name);
        self.storage.push(Entry { name: name.to_string(), version, is_file, children, made_in: self.step, node });
        let entry = self.storage.len() - 1;
        if !is_file {
            let pictures = self.pictures(entry);
            self.nodes.set_children(node, pictures);
        }
        self.all.push(entry);
        entry
    }

    fn pictures(&self, entry: usize) -> Vec<Node> {
        self.storage[entry].children.iter().map(|&child| self.storage[child].node).collect()
    }

    fn build(&mut self, spec: &Json) -> usize {
        if !spec.contains("children") {
            return self.make(spec["name"].as_str(), 1, true, Vec::new());
        }
        let mut children = Vec::new();
        for child in spec["children"].as_array() {
            children.push(self.build(child));
        }
        self.make(spec["name"].as_str(), 0, false, children)
    }

    /// A version of `entry` in which the file at path[depth:] is new. Entries this step has already made
    /// are its own to change; anything older is copied, sharing all its other children.
    fn write_at(&mut self, entry: usize, path: &[String], depth: usize) -> usize {
        if depth == path.len() {
            let name = self.storage[entry].name.clone();
            let leaf = self.make(&name, self.storage[entry].version + 1, true, Vec::new());
            self.nodes.note(self.storage[leaf].node, format!("v{}", self.storage[leaf].version));
            self.mark_fresh(leaf);
            return leaf;
        }
        let mut k = 0;
        while self.storage[self.storage[entry].children[k]].name != path[depth] {
            k += 1;
        }
        let changed = self.write_at(self.storage[entry].children[k], path, depth + 1);
        if self.storage[entry].made_in == self.step {
            if changed != self.storage[entry].children[k] {
                self.storage[entry].children[k] = changed;
                let pictures = self.pictures(entry);
                self.nodes.set_children(self.storage[entry].node, pictures);
            }
            return entry;
        }
        let mut children = self.storage[entry].children.clone();
        children[k] = changed;
        let name = self.storage[entry].name.clone();
        let copy = self.make(&name, 0, false, children);
        self.mark_fresh(copy);
        copy
    }

    fn mark_fresh(&mut self, entry: usize) {
        self.nodes.mark(self.storage[entry].node, "frontier");
        self.fresh.push(entry);
    }

    fn reach(&self, entry: usize, reached: &mut Vec<usize>) {
        if reached.contains(&entry) {
            return;
        }
        reached.push(entry);
        for &child in &self.storage[entry].children {
            self.reach(child, reached);
        }
    }
}

struct Totals {
    copied: i64, // entries copied in all
    full: i64,   // what full copies would have cost
}

/// Carry out the scripted steps.
fn run_steps(
    workspace: &mut Workspace,
    steps: &Json,
    cost: &mut TracedGrid,
    mut outbox: Option<&mut TracedGrid>,
    t: &Tracer,
) -> Totals {
    let mut copied_total = 0;
    let mut full_total = 0;
    let mut sent_rows: Vec<usize> = Vec::new(); // rows of the outbox
    let mut sent_after: Vec<usize> = Vec::new(); // the snapshot each message was sent after
    let mut shown = 0; // the number of snapshots last shown
    for step in steps.as_array() {
        let kind = step["do"].as_str();
        if kind == "rewind" {
            let to = step["to"].as_usize();
            let keep = step["keep"].as_bool();
            if keep {
                let kept = workspace.snapshot();
                t.note(format!("Keep this attempt as snapshot s{kept}, then go back to s{to} to try another way"));
                shown = workspace.snapshots.len();
                t.set("snapshots", shown);
            }
            let released = workspace.rewind(to);
            if !keep {
                t.note(format!(
                    "Rewind to s{to}: the pointer moves back, and the {released} entries only the abandoned step made \
                     are released"
                ));
            }
            let mut still_sent = 0;
            for k in 0..sent_rows.len() {
                if sent_after[k] >= to
                    && let Some(outbox) = outbox.as_deref()
                {
                    outbox.mark(sent_rows[k], 0, "target");
                    still_sent += 1;
                }
            }
            if still_sent > 0 {
                t.note(
                    "What was sent after that snapshot is not in the tree: the rewind restores every file and leaves \
                     the message sent",
                );
            }
            continue;
        }
        let before = workspace.snapshot();
        if workspace.snapshots.len() != shown {
            shown = workspace.snapshots.len();
            t.set("snapshots", shown);
        }
        workspace.begin_step();
        if kind == "send"
            && let Some(outbox) = outbox.as_deref_mut()
        {
            let row = outbox.add_labelled_row(step["text"].as_str());
            outbox.set(row, 0, workspace.step);
            sent_rows.push(row);
            sent_after.push(before);
            continue;
        }
        let full = workspace.count(workspace.current);
        let paths = &step["paths"];
        for path in paths.as_array() {
            workspace.write(&split_path(path.as_str()));
        }
        let copied = workspace.made_this_step();
        let row = cost.add_labelled_row(&format!("step {}: {}", workspace.step, step["what"].as_str()));
        cost.set(row, FILES, paths.len());
        cost.set(row, COPIED, copied);
        cost.set(row, FULL, full);
        copied_total += copied;
        full_total += full;
        if copied == full {
            t.note(format!(
                "Every file changed, so every directory above them is copied too: {copied} new entries, the same as \
                 a full copy. Nothing is shared with the snapshot"
            ));
        }
    }
    Totals { copied: copied_total, full: full_total }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "New in this step");
    t.legend("target", "Outside the workspace: a rewind cannot undo it");
    let mut workspace = Workspace::new(t, &input["workspace"]);
    let mut cost = t.table("cost", NO_LABELS, &["files written", "entries copied", "full copy"]);
    let mut sends = false;
    for step in input["steps"].as_array() {
        sends = sends || step["do"].as_str() == "send";
    }
    let mut outbox: Option<TracedGrid> = None;
    if sends {
        outbox = Some(t.table("sent messages", NO_LABELS, &["step"]));
    }
    let totals = run_steps(&mut workspace, &input["steps"], &mut cost, outbox.as_mut(), t);
    t.set("entries copied in all", totals.copied);
    t.set("full copies would be", totals.full);
    let mut files = Vec::new();
    workspace.files(workspace.current, "", &mut files);
    let mut changed = String::new();
    for file in &files {
        if file.version > 1 {
            changed += &format!("{}{} v{}", if changed.is_empty() { "" } else { ", " }, file.path, file.version);
        }
    }
    let mut versions = workspace.snapshots.clone();
    if !versions.contains(&workspace.current) {
        versions.push(workspace.current);
    }
    let mut held = 0;
    for &root in &versions {
        held += workspace.count(root);
    }
    t.note(format!(
        "The workspace ends with {}. The {} versions still kept (the snapshots and the workspace as it is now) are \
         held in {} entries; as separate copies they would take {held}",
        if changed.is_empty() { "every file as it began" } else { &changed },
        versions.len(),
        workspace.entries()
    ));
}
