//! Git object store: every object is kept under the hash of its own content. A blob is the content of
//! one file, a tree is a directory listing (names and the hashes of blobs), and a commit names one tree, its
//! parent commits and a message. Writing content that is already there finds the same hash and stores
//! nothing, so a commit that changes one file adds one blob, one tree and one commit, and shares the rest.

use algoviz::prelude::*;

/// 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits.
fn fnv1a(text: &str) -> u32 {
    let mut h: u32 = 2166136261;
    for &ch in text.as_bytes() {
        h ^= ch as u32;
        h = h.wrapping_mul(16777619); // unsigned arithmetic keeps the low 32 bits
    }
    h
}

/// Fold a 32-bit hash to 16 bits by xoring its two halves, so that four hex digits show it.
fn fold16(h: u32) -> i64 {
    ((h >> 16) ^ (h % 65536)) as i64
}

/// A 16-bit hash as four hexadecimal digits.
fn hex4(h: i64) -> String {
    let digits = b"0123456789abcdef";
    let mut out = String::new();
    let mut shift = 12;
    while shift >= 0 {
        out.push(digits[((h >> shift) % 16) as usize] as char);
        shift -= 4;
    }
    out
}

/// One object names another: the object, the object it names, and under which name.
struct Link {
    source: usize,
    target: usize,
    name: String,
}

/// A file of a snapshot: its name and its content.
#[derive(Clone)]
struct File {
    name: String,
    content: String,
}

/// One step of the history: a commit to make.
struct Step {
    name: String,
    branch: String,
    parents: Vec<String>,
    files: Vec<File>,
}

/// The objects, each found by the hash of its content. With a picture, every write is shown on it.
struct Store<'a> {
    hashes: Vec<i64>,
    contents: Vec<String>,
    links: Vec<Link>,
    found: i64,          // how many writes found their object already stored
    touched: Vec<usize>, // the objects the commit being made has written or found
    picture: Option<&'a TracedGraph>,
    t: Tracer,
}

impl<'a> Store<'a> {
    fn new(picture: Option<&'a TracedGraph>, t: &Tracer) -> Store<'a> {
        Store {
            hashes: Vec::new(),
            contents: Vec::new(),
            links: Vec::new(),
            found: 0,
            touched: Vec::new(),
            picture,
            t: t.clone(),
        }
    }

    fn size(&self) -> usize {
        self.hashes.len()
    }

    /// Store this content under its hash, unless an object with that hash is already there. Return the
    /// object's number.
    fn put(&mut self, content: &str) -> usize {
        let h = fold16(fnv1a(content));
        self.t.set("content", content);
        self.t.set("hash", hex4(h));
        for k in 0..self.size() {
            if self.hashes[k] == h {
                self.found += 1;
                self.show(k, "path");
                return k;
            }
        }
        self.hashes.push(h);
        self.contents.push(content.to_string());
        self.show(self.size() - 1, "done");
        self.size() - 1
    }

    /// Record that object `source` names object `target`. This is already said by the content of `source`;
    /// the list is kept for the picture.
    fn link(&mut self, source: usize, target: usize, name: &str) {
        self.links.push(Link { source, target, name: name.to_string() });
        if let Some(picture) = self.picture {
            picture.mark_edge(source, target, "visited");
            picture.label_edge(source, target, name);
        }
    }

    /// The commit is made: what it wrote or found is now simply in the store.
    fn settle(&mut self) {
        if let Some(picture) = self.picture {
            for &k in &self.touched {
                picture.mark_node(k, "visited");
            }
        }
        self.touched.clear();
    }

    fn show(&mut self, k: usize, state: &str) {
        self.touched.push(k);
        if let Some(picture) = self.picture {
            picture.mark_node(k, state);
        }
    }
}

/// The files in order of name (an insertion sort), so that one directory always gives one listing.
fn by_name(files: &[File]) -> Vec<File> {
    let mut ordered = files.to_vec();
    for i in 1..ordered.len() {
        let mut j = i;
        while j > 0 && ordered[j].name < ordered[j - 1].name {
            ordered.swap(j, j - 1);
            j -= 1;
        }
    }
    ordered
}

/// Write a snapshot: a blob for each file, a tree that lists them, and a commit that names the tree and
/// the parent commits. Return the commit object's number.
fn commit(store: &mut Store, message: &str, files: &[File], parents: &[usize]) -> usize {
    let mut listing = "tree".to_string();
    let mut names: Vec<String> = Vec::new(); // for each different blob in the tree, the file names it is listed under
    let mut blobs: Vec<usize> = Vec::new();
    for file in by_name(files) {
        let blob = store.put(&format!("blob {}", file.content));
        listing += &format!(" {}={}", file.name, hex4(store.hashes[blob]));
        if let Some(seen) = blobs.iter().position(|&b| b == blob) {
            names[seen] += &format!(", {}", file.name); // two files with the same content are one blob
        } else {
            blobs.push(blob);
            names.push(file.name.clone());
        }
    }
    let mut stored = store.size();
    let tree = store.put(&listing);
    if tree == stored {
        // a new tree
        for k in 0..blobs.len() {
            store.link(tree, blobs[k], &names[k]);
        }
    }
    let mut text = format!("commit {message} tree={}", hex4(store.hashes[tree]));
    for &parent in parents {
        text += &format!(" parent={}", hex4(store.hashes[parent]));
    }
    stored = store.size();
    let made = store.put(&text);
    if made == stored {
        store.link(made, tree, "tree");
        for &parent in parents {
            store.link(made, parent, "parent");
        }
    }
    made
}

/// Make every commit of the history, in order. Return the object number of each commit.
fn play(history: &[Step], store: &mut Store, t: &Tracer) -> Vec<usize> {
    let mut made: Vec<usize> = Vec::new();
    for step in history {
        let mut parents = Vec::new();
        for parent in &step.parents {
            for k in 0..made.len() {
                if history[k].name == *parent {
                    parents.push(made[k]);
                }
            }
        }
        let before = store.size();
        let found = store.found;
        t.set("commit", step.name.as_str());
        made.push(commit(store, &step.name, &step.files, &parents));
        t.set("objects stored", store.size());
        let wrote = store.size() - before;
        if store.found > found {
            t.note(format!(
                "{} wrote {wrote} new object{} and found {} already stored",
                step.name,
                if wrote != 1 { "s" } else { "" },
                store.found - found
            ));
        } else {
            t.note(format!("{} wrote {wrote} new objects: nothing it needed was stored yet", step.name));
        }
        store.settle();
    }
    made
}

/// Where each object goes in the picture: commits in a row at the top, the tree of each under its first
/// commit, blobs along the bottom.
fn drawing(history: &[Step], plan: &Store, commits: &[usize]) -> Json {
    let count = plan.hashes.len();
    let mut x = vec![0.0f64; count];
    let mut y = vec![0.0f64; count];
    let mut is_commit = vec![false; count];
    let mut is_tree = vec![false; count];
    for i in 0..commits.len() {
        is_commit[commits[i]] = true;
        x[commits[i]] = (2.0 * i as f64 + 1.0) / (2.0 * commits.len() as f64);
        y[commits[i]] = if history[i].branch == "main" { 0.08 } else { 0.3 };
    }
    let mut trees = 0;
    for link in &plan.links {
        if link.name == "tree" && !is_tree[link.target] {
            is_tree[link.target] = true;
            trees += 1;
            x[link.target] = x[link.source];
            y[link.target] = 0.62;
        }
    }
    let blobs = count as i64 - commits.len() as i64 - trees;
    let mut seen = 0;
    let mut nodes = Vec::new();
    for k in 0..count {
        if !is_commit[k] && !is_tree[k] {
            x[k] = (2.0 * seen as f64 + 1.0) / (2.0 * blobs as f64);
            y[k] = 0.94;
            seen += 1;
        }
        nodes.push(Json::object(vec![
            ("label", Json::from(hex4(plan.hashes[k]))),
            ("x", Json::from(x[k])),
            ("y", Json::from(y[k])),
        ]));
    }
    let edges: Vec<Json> =
        plan.links.iter().map(|link| Json::from(vec![link.source as i64, link.target as i64])).collect();
    Json::object(vec![("directed", Json::from(true)), ("nodes", Json::Array(nodes)), ("edges", Json::Array(edges))])
}

fn read(input: &Json) -> Vec<Step> {
    let mut history = Vec::new();
    for entry in input["commits"].as_array() {
        let mut files = Vec::new();
        for file in entry["files"].as_array() {
            files.push(File { name: file[0].as_str().to_string(), content: file[1].as_str().to_string() });
        }
        history.push(Step {
            name: entry["name"].as_str().to_string(),
            branch: entry["branch"].as_str().to_string(),
            parents: entry["parents"].as_string_vec(),
            files,
        });
    }
    history
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("rejected", "Not written yet");
    t.legend("done", "Written by this commit");
    t.legend("path", "Already stored: found by its hash, not written again");
    t.legend("visited", "In the store");
    let history = read(input);
    // A first run, not shown, finds out which objects there will be, so that the picture has a place for each.
    let quiet = Tracer::none();
    let mut plan = Store::new(None, &quiet);
    let commits = play(&history, &mut plan, &quiet);
    let picture = t.graph("objects", &drawing(&history, &plan, &commits));
    for k in 0..picture.size() {
        picture.mark_node(k, "rejected");
    }
    let mut store = Store::new(Some(&picture), t);
    play(&history, &mut store, t);
    let mut whole = 0;
    for step in &history {
        whole += 2 + step.files.len();
    }
    t.note(format!(
        "{} snapshot{} stored whole would be {whole} objects. Stored by content they are {}",
        history.len(),
        if history.len() != 1 { "s" } else { "" },
        store.size()
    ));
}
