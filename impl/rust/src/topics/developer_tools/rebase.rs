//! Rebasing: move a branch so that it starts from another commit. Find the merge base, the nearest
//! commit both lines of history share, by walking back through parents. Then replay each commit of the
//! branch on top of the new base, oldest first: the change a commit made to its parent is applied to the new
//! tip as a three-way merge, and the result is a new commit with a new parent and so a new id. A commit
//! whose change is already there is dropped, and a conflict stops the replay. Merging the same two tips
//! instead makes one commit with two parents and rewrites nothing. Every letter stands for one line.

use algoviz::prelude::*;

fn at(i: i64) -> usize {
    i as usize
}

fn length(text: &str) -> i64 {
    text.len() as i64
}

/// 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits.
fn fnv1a(text: &str) -> u32 {
    let mut h: u32 = 2166136261;
    for &ch in text.as_bytes() {
        h ^= ch as u32;
        h = h.wrapping_mul(16777619); // unsigned arithmetic keeps the low 32 bits
    }
    h
}

/// A 32-bit hash folded to 16 bits by xoring its halves, as four hexadecimal digits.
fn hex4(h: u32) -> String {
    let folded = (h >> 16) ^ (h % 65536);
    let digits = b"0123456789abcdef";
    let mut out = String::new();
    let mut shift = 12;
    while shift >= 0 {
        out.push(digits[((folded >> shift) % 16) as usize] as char);
        shift -= 4;
    }
    out
}

/// Commits, each with one parent (-1 for the first), the file as it is at that commit, and an id that is
/// the hash of the parent's id, the file and the message. A merge commit has a second parent.
struct History<'a> {
    names: Vec<String>,
    parent: Vec<i64>,
    other: Vec<i64>, // the second parent of a merge commit, or -1
    files: Vec<String>,
    ids: Vec<String>,
    picture: Option<&'a TracedGraph>,
}

impl History<'_> {
    fn size(&self) -> i64 {
        self.names.len() as i64
    }

    fn add(&mut self, name: &str, above_commit: i64, file: &str, message: &str, second: i64) -> i64 {
        let mut above = if above_commit >= 0 { self.ids[at(above_commit)].clone() } else { String::new() };
        if second >= 0 {
            above += &format!("+{}", self.ids[at(second)]);
        }
        self.names.push(name.to_string());
        self.parent.push(above_commit);
        self.other.push(second);
        self.files.push(file.to_string());
        self.ids.push(hex4(fnv1a(&format!("{above}|{file}|{message}"))));
        self.size() - 1
    }

    fn index(&self, name: &str) -> i64 {
        self.names.iter().position(|n| n == name).map_or(-1, |k| k as i64)
    }

    fn mark(&self, commit: i64, state: &str) {
        if let Some(picture) = self.picture {
            picture.mark_node(commit, state);
        }
    }
}

/// Line `side` up with `base` along a longest common subsequence. Return, for each line of the base, the
/// line of `side` it is matched with, or -1 if the side changed or deleted it.
fn align(base: &[u8], side: &[u8]) -> Vec<i64> {
    let n = base.len();
    let m = side.len();
    // longest[i][j]: the most lines base[i:] and side[j:] share
    let mut longest = vec![vec![0i64; m + 1]; n + 1];
    for i in (0..n).rev() {
        for j in (0..m).rev() {
            if base[i] == side[j] {
                longest[i][j] = longest[i + 1][j + 1] + 1;
            } else {
                longest[i][j] = longest[i + 1][j].max(longest[i][j + 1]);
            }
        }
    }
    let mut matched = vec![-1i64; n];
    let mut i = 0;
    let mut j = 0;
    while i < n && j < m {
        if base[i] == side[j] {
            matched[i] = j as i64;
            i += 1;
            j += 1;
        } else if longest[i + 1][j] >= longest[i][j + 1] {
            i += 1;
        } else {
            j += 1;
        }
    }
    matched
}

/// A run of lines as it is named in a caption.
fn show(lines: &str) -> &str {
    if lines.is_empty() { "nothing" } else { lines }
}

/// Apply to `tip` the change that turns `before` into `after`: a three-way merge whose base is `before`.
/// Return how many regions of the tip were changed, or -1 at a conflict.
fn replay(before: &TracedText, after: &TracedText, tip: &mut TracedText, t: &Tracer) -> i64 {
    let base = before.as_str().to_string();
    let theirs = after.as_str().to_string();
    let ours = tip.as_str().to_string();
    let in_ours = align(base.as_bytes(), ours.as_bytes());
    let in_theirs = align(base.as_bytes(), theirs.as_bytes());
    let n = length(&base);
    let mut b: i64 = 0; // how far the walk has come in the base, in the tip and in the commit
    let mut o: i64 = 0;
    let mut th: i64 = 0;
    let mut shift: i64 = 0; // how much longer the tip has grown through the regions already applied
    let mut applied = 0;
    while b < n || o < length(&ours) || th < length(&theirs) {
        let mut end = b;
        while end < n && (in_ours[at(end)] < 0 || in_theirs[at(end)] < 0) {
            end += 1;
        }
        let our_end = if end < n { in_ours[at(end)] } else { length(&ours) };
        let their_end = if end < n { in_theirs[at(end)] } else { length(&theirs) };
        if end == b && our_end == o && their_end == th {
            // a line all three have: step over it
            b += 1;
            o += 1;
            th += 1;
            continue;
        }
        let was = &base[at(b)..at(end)];
        let mine = &ours[at(o)..at(our_end)];
        let changed = &theirs[at(th)..at(their_end)];
        if changed != was {
            // the commit changed this region
            for k in th..their_end {
                after.mark(k, "frontier");
            }
            if mine == was {
                tip.splice(o + shift, our_end - o, changed);
                for k in 0..length(changed) {
                    tip.mark(o + shift + k, "done");
                }
                shift += length(changed) - (our_end - o);
                applied += 1;
            } else if mine != changed {
                for k in o + shift..our_end + shift {
                    tip.mark(k, "target");
                }
                t.note(format!(
                    "Conflict: the commit turns {} into {}, but the new base has {} there",
                    show(was),
                    show(changed),
                    show(mine)
                ));
                return -1;
            }
        }
        b = end;
        o = our_end;
        th = their_end;
    }
    applied
}

/// The nearest commit that both `a` and `b` descend from: mark every ancestor of `a`, then walk back
/// from `b` to the first marked commit.
fn merge_base(h: &History, a: i64, b: i64) -> i64 {
    let mut seen = vec![false; at(h.size())];
    let mut c = a;
    while c >= 0 {
        seen[at(c)] = true;
        h.mark(c, "visited");
        c = h.parent[at(c)];
    }
    c = b;
    while c >= 0 && !seen[at(c)] {
        h.mark(c, "frontier");
        c = h.parent[at(c)];
    }
    if c >= 0 {
        h.mark(c, "pivot");
    }
    c
}

/// Show another version of the file on a strip.
fn load(strip: &mut TracedText, file: &str) {
    let size = strip.size();
    strip.splice(0, size, file);
}

/// The three strips the replay works on.
struct Strips<'a> {
    before: &'a mut TracedText,
    after: &'a mut TracedText,
    tip: &'a mut TracedText,
}

/// Replay the commits that `branch` has and `onto` has not on top of `onto`. Return the new tip of the
/// branch, or -1 if the replay stopped at a conflict.
fn rebase(h: &mut History, branch: i64, onto: i64, strips: Strips, t: &Tracer) -> i64 {
    let Strips { before, after, tip } = strips;
    let base = merge_base(h, onto, branch);
    t.set("merge base", if base >= 0 { h.names[at(base)].as_str() } else { "none" });
    if base == onto {
        t.note(format!(
            "{} already starts from {}: there is nothing to replay",
            h.names[at(branch)],
            h.names[at(onto)]
        ));
        return branch;
    }
    let mut todo = Vec::new(); // the commits to replay, oldest first
    let mut c = branch;
    while c != base {
        todo.insert(0, c);
        c = h.parent[at(c)];
    }
    let mut last = onto;
    for c in todo {
        h.mark(c, "active");
        t.set("replaying", h.names[at(c)].as_str());
        let parent_file = if h.parent[at(c)] >= 0 { h.files[at(h.parent[at(c)])].clone() } else { String::new() };
        load(before, &parent_file);
        load(after, &h.files[at(c)]);
        let applied = replay(before, after, tip, t);
        if applied < 0 {
            h.mark(c, "target");
            return -1;
        }
        if applied == 0 {
            h.mark(c, "tree");
            t.note(format!("The change of {} is already in the new base: it is dropped", h.names[at(c)]));
            continue;
        }
        let name = h.names[at(c)].clone();
        last = h.add(&format!("{name}'"), last, tip.as_str(), &name, -1);
        h.mark(last, "done");
        h.mark(c, "path");
        t.note(format!(
            "{} makes the change of {name} on a new parent, so it is a new commit: id {}, where {name} is {}",
            h.names[at(last)],
            h.ids[at(last)],
            h.ids[at(c)]
        ));
    }
    last
}

/// Merge `branch` into `onto`: one three-way merge of the two tips with the merge base as the base.
/// Return the merge commit, or -1 at a conflict.
fn merge(h: &mut History, branch: i64, onto: i64, strips: Strips, t: &Tracer) -> i64 {
    let Strips { before, after, tip } = strips;
    let base = merge_base(h, onto, branch);
    t.set("merge base", if base >= 0 { h.names[at(base)].as_str() } else { "none" });
    if base == onto || base == branch {
        t.note("One tip is an ancestor of the other: there is nothing to merge");
        return if base == onto { branch } else { onto };
    }
    let base_file = if base >= 0 { h.files[at(base)].clone() } else { String::new() };
    load(before, &base_file);
    load(after, &h.files[at(branch)]);
    if replay(before, after, tip, t) < 0 {
        h.mark(branch, "target");
        return -1;
    }
    let made = h.add("m", onto, tip.as_str(), "merge", branch);
    h.mark(made, "done");
    made
}

/// The history as a picture: the line that leads to `onto`, and anything made by the run, in one row, and
/// the other commits in a row below; a commit sits one column to the right of its parent.
fn drawing(h: &History, onto: i64, first_new: i64) -> Json {
    let count = h.size();
    let mut upper = vec![false; at(count)];
    for k in first_new..count {
        upper[at(k)] = true;
    }
    let mut c = onto;
    while c >= 0 {
        upper[at(c)] = true;
        c = h.parent[at(c)];
    }
    let mut column = vec![0i64; at(count)];
    let mut columns = 1;
    for k in 0..count {
        if h.parent[at(k)] >= 0 {
            column[at(k)] = column[at(h.parent[at(k)])] + 1;
        }
        columns = columns.max(column[at(k)] + 1);
    }
    let mut nodes = Vec::new();
    let mut edges = Vec::new();
    for k in 0..count {
        let x = (2.0 * column[at(k)] as f64 + 1.0) / (2.0 * columns as f64);
        nodes.push(Json::object(vec![
            ("label", Json::from(&h.names[at(k)])),
            ("x", Json::from(x)),
            ("y", Json::from(if upper[at(k)] { 0.25 } else { 0.8 })),
        ]));
        if h.parent[at(k)] >= 0 {
            edges.push(Json::from(vec![k, h.parent[at(k)]]));
        }
        if h.other[at(k)] >= 0 {
            edges.push(Json::from(vec![k, h.other[at(k)]]));
        }
    }
    Json::object(vec![("directed", Json::from(true)), ("nodes", Json::Array(nodes)), ("edges", Json::Array(edges))])
}

fn read(input: &Json) -> History<'static> {
    let mut h = History {
        names: Vec::new(),
        parent: Vec::new(),
        other: Vec::new(),
        files: Vec::new(),
        ids: Vec::new(),
        picture: None,
    };
    for commit in input["commits"].as_array() {
        let above = commit["parent"].as_str();
        let name = commit["name"].as_str();
        let parent = if above.is_empty() { -1 } else { h.index(above) };
        h.add(name, parent, commit["file"].as_str(), name, -1);
    }
    h
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("rejected", "Not made yet");
    t.legend("visited", "Ancestor of the new base");
    t.legend("frontier", "On the branch only");
    t.legend("pivot", "Merge base");
    t.legend("active", "Being replayed");
    t.legend("done", "New commit, and the lines it changed");
    t.legend("path", "Replayed: the old commit is left behind");
    t.legend("tree", "Dropped: already in the new base");
    t.legend("target", "Conflict");
    let merging = input["mode"].as_str() == "merge";
    let mut h = read(input);
    let originals = h.size();
    let branch = h.index(input["branch"].as_str());
    let onto = h.index(input["onto"].as_str());
    // A first run, not shown, finds out which commits will be made, so that the picture has a place for each.
    let mut plan = read(input);
    let quiet = Tracer::none();
    let mut quiet_before = quiet.text("parent", "");
    let mut quiet_after = quiet.text("commit", "");
    let mut quiet_tip = quiet.text("tip", plan.files[at(onto)].as_str());
    let quiet_strips = Strips { before: &mut quiet_before, after: &mut quiet_after, tip: &mut quiet_tip };
    if merging {
        merge(&mut plan, branch, onto, quiet_strips, &quiet);
    } else {
        rebase(&mut plan, branch, onto, quiet_strips, &quiet);
    }
    let picture = t.graph("history", &drawing(&plan, onto, originals));
    h.picture = Some(&picture);
    for k in originals..plan.size() {
        h.mark(k, "rejected");
    }
    let mut before = t.text("parent", "");
    let mut after = t.text("commit", "");
    let mut tip = t.text("new tip", h.files[at(onto)].as_str());
    let strips = Strips { before: &mut before, after: &mut after, tip: &mut tip };
    if merging {
        let made = merge(&mut h, branch, onto, strips, t);
        if made < 0 {
            t.note("The merge stops with a conflict left to resolve by hand");
        } else if made >= originals {
            t.note(format!(
                "One new commit, m, has two parents, {} and {}. Nothing was rewritten: every old commit is still in \
                 the history, and the history is no longer a line",
                h.names[at(onto)],
                h.names[at(branch)]
            ));
        }
        return;
    }
    let made = rebase(&mut h, branch, onto, strips, t);
    let replayed = h.size() - originals;
    if made < 0 {
        t.note(format!(
            "The replay stops after {replayed} new commit{}. Someone has to resolve the conflict and continue, or give \
             up and go back to {}",
            if replayed != 1 { "s" } else { "" },
            h.names[at(branch)]
        ));
    } else if made >= originals {
        t.note(format!(
            "The branch now ends at {}, in one line after {}, as if the work had started there. The commits are new \
             ones; the old ones are left behind with no branch on them",
            h.names[at(made)],
            h.names[at(onto)]
        ));
    } else if made == onto {
        t.note(format!("Every change of the branch is already in {}: the branch now ends there", h.names[at(onto)]));
    }
}
