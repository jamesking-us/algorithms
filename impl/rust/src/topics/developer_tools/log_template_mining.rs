// Log template mining with a Drain-style parse tree. Each log line is split into tokens and routed
// down a tree of fixed depth: first by its number of tokens, then by its first few tokens (a token
// holding a digit is routed as the wildcard <*>, since it is probably a variable). The leaf it reaches
// holds a short list of templates of that length. The line joins the most similar template if the share
// of positions where the two agree reaches a threshold, and every position where they differ becomes
// <*>; otherwise the line starts a new template. Wildcards in a template count as neither agreeing nor
// differing, as in the original algorithm.
use std::collections::BTreeMap;

use algoviz::prelude::*;

const WILDCARD: &str = "<*>";
const LINE: usize = 0; // the rows of the comparison table
const TEMPLATE: usize = 1;

fn has_digit(token: &str) -> bool {
    token.chars().any(|ch| ch.is_ascii_digit())
}

fn split(line: &str) -> Vec<String> {
    let mut tokens = Vec::new();
    let mut token = String::new();
    for ch in line.chars() {
        if ch == ' ' {
            if !token.is_empty() {
                tokens.push(token.clone());
            }
            token.clear();
        } else {
            token.push(ch);
        }
    }
    if !token.is_empty() {
        tokens.push(token);
    }
    tokens
}

fn join(tokens: &[String]) -> String {
    tokens.join(" ")
}

// How many positions agree, and how many of the template's tokens are wildcards.
fn similarity(tmpl: &[String], tokens: &[String]) -> (i64, i64) {
    let mut same = 0;
    let mut wildcards = 0;
    for (word, token) in tmpl.iter().zip(tokens) {
        if word == WILDCARD {
            wildcards += 1;
        } else if word == token {
            same += 1;
        }
    }
    (same, wildcards)
}

fn column_labels(width: usize) -> Vec<String> {
    (0..width).map(|k| (k + 1).to_string()).collect()
}

struct Miner {
    depth: usize,   // how many leading tokens route a line
    threshold: i64, // in percent
    t: Tracer,
    tree: TracedGraph,
    root: usize,
    compare: TracedGrid,
    children: Vec<BTreeMap<String, usize>>, // tree node -> key -> child
    groups: BTreeMap<usize, Vec<usize>>,    // leaf node -> the templates in it
    templates: Vec<Vec<String>>,
    counts: Vec<i64>,
    template_node: Vec<usize>, // the tree node drawn for each template
    shown: Vec<Vec<String>>,
    marks: Vec<Vec<String>>,
    lit: Vec<usize>, // the tree nodes marked for the current line
    split_noted: bool,
    shown_template: String, // the template the variables show; "" for none
}

impl Miner {
    fn new(depth: usize, threshold: i64, width: usize, t: &Tracer) -> Miner {
        let mut tree = t.empty_graph_with_layout("parse tree", true, "layers-down");
        let root = tree.add_node("root");
        let compare = t.table("compare", &["line", "template"], &column_labels(width));
        Miner {
            depth,
            threshold,
            t: t.clone(),
            tree,
            root,
            compare,
            children: vec![BTreeMap::new()],
            groups: BTreeMap::new(),
            templates: Vec::new(),
            counts: Vec::new(),
            template_node: Vec::new(),
            shown: vec![vec![String::new(); width]; 2],
            marks: vec![vec!["idle".to_string(); width]; 2],
            lit: Vec::new(),
            split_noted: false,
            shown_template: String::new(),
        }
    }

    fn templates(&self) -> usize {
        self.templates.len()
    }

    fn template_tokens(&self, k: usize) -> &[String] {
        &self.templates[k]
    }

    fn count(&self, k: usize) -> i64 {
        self.counts[k]
    }

    // Parse one line and return the number of the template it joins.
    fn add(&mut self, line: &str) -> usize {
        for &node in &self.lit {
            self.tree.mark_node(node, "idle");
        }
        self.lit.clear();
        let tokens = split(line);
        let n = tokens.len() as i64;
        self.show_row(LINE, &tokens);
        for k in 0..tokens.len() {
            self.mark_cell(LINE, k, if k < self.depth { "active" } else { "idle" });
        }
        let leaf = self.route(&tokens);
        let group = self.groups.entry(leaf).or_default().clone();
        if group.is_empty() {
            self.show_row(TEMPLATE, &[]);
            self.show_template(None);
            self.t.set("similarity", "no template in this leaf yet");
        }
        let mut best: Option<usize> = None;
        let mut best_same = -1;
        let mut best_wildcards = -1;
        for &number in &group {
            let tmpl = self.templates[number].clone();
            self.show_row(TEMPLATE, &tmpl);
            self.show_template(Some(number));
            for (k, word) in tmpl.iter().enumerate() {
                if word == WILDCARD {
                    self.mark_cell(TEMPLATE, k, "frontier");
                } else {
                    self.mark_cell(TEMPLATE, k, if *word == tokens[k] { "done" } else { "rejected" });
                }
            }
            let (same, wildcards) = similarity(&tmpl, &tokens);
            self.t.set("similarity", format!("T{}: {}/{} = {}%", number + 1, same, n, same * 100 / n));
            if same > best_same || (same == best_same && wildcards > best_wildcards) {
                best = Some(number);
                best_same = same;
                best_wildcards = wildcards;
            }
        }
        let best = match best {
            Some(b) if best_same * 100 >= self.threshold * n => {
                self.counts[b] += 1;
                let mut changed = false;
                for (k, token) in tokens.iter().enumerate().take(self.templates[b].len()) {
                    let word = &mut self.templates[b][k];
                    if *word != WILDCARD && *word != *token {
                        *word = WILDCARD.to_string();
                        changed = true;
                    }
                }
                if changed {
                    let tmpl = self.templates[b].clone();
                    self.show_row(TEMPLATE, &tmpl);
                    for (k, word) in tmpl.iter().enumerate() {
                        if word == WILDCARD {
                            self.mark_cell(TEMPLATE, k, "frontier");
                        }
                    }
                    self.t.note(format!("T{} absorbs the line: the positions that differ become {}", b + 1, WILDCARD));
                }
                b
            }
            _ => {
                if best.is_some() && !self.split_noted {
                    self.split_noted = true;
                    self.t.note(format!(
                        "No template in this leaf reaches {}%: the line starts a new one",
                        self.threshold
                    ));
                }
                let made = self.templates();
                self.templates.push(tokens.clone());
                self.counts.push(1);
                self.groups.get_mut(&leaf).unwrap().push(made);
                let node = self.tree.add_node(&format!("T{}", made + 1));
                self.children.push(BTreeMap::new());
                self.tree.add_edge(leaf, node);
                self.template_node.push(node);
                made
            }
        };
        self.show_template(Some(best));
        self.tree.set_value(self.template_node[best], self.counts[best]);
        self.light(self.template_node[best]);
        best
    }

    // Put tokens in one row of the comparison table, changing only cells that differ.
    fn show_row(&mut self, row: usize, tokens: &[String]) {
        for k in 0..self.shown[row].len() {
            let text = if k < tokens.len() { tokens[k].clone() } else { String::new() };
            if text != self.shown[row][k] {
                if text.is_empty() {
                    self.compare.clear(row, k);
                } else {
                    self.compare.set_text(row, k, &text);
                }
                self.shown[row][k] = text.clone();
            }
            if text.is_empty() {
                self.mark_cell(row, k, "idle");
            }
        }
    }

    // Show template `number` (None for none) in the variables, if it changes.
    fn show_template(&mut self, number: Option<usize>) {
        let text = match number {
            None => String::new(),
            Some(number) => format!("T{}: {}", number + 1, join(&self.templates[number])),
        };
        if text == self.shown_template {
            return;
        }
        if number.is_none() {
            self.t.set("template", Json::Null);
        } else {
            self.t.set("template", text.as_str());
        }
        self.shown_template = text;
    }

    fn mark_cell(&mut self, row: usize, k: usize, state: &str) {
        if self.marks[row][k] != state {
            self.compare.mark(row, k, state);
            self.marks[row][k] = state.to_string();
        }
    }

    fn light(&mut self, node: usize) {
        self.tree.mark_node(node, "active");
        self.lit.push(node);
    }

    // The child of a tree node under `key`, made if it is new.
    fn child(&mut self, node: usize, key: &str) -> usize {
        if let Some(&found) = self.children[node].get(key) {
            return found;
        }
        let made = self.tree.add_node(key);
        self.tree.add_edge(node, made);
        self.children.push(BTreeMap::new());
        self.children[node].insert(key.to_string(), made);
        made
    }

    // Walk from the root to the leaf for these tokens, making nodes as needed.
    fn route(&mut self, tokens: &[String]) -> usize {
        let key = format!("len {}", tokens.len());
        if !self.children[self.root].contains_key(&key) && !self.templates.is_empty() {
            self.t.note(format!(
                "The first line with {} tokens: it can only join a template of the same length",
                tokens.len()
            ));
        }
        let mut node = self.child(self.root, &key);
        self.light(node);
        for token in tokens.iter().take(self.depth) {
            node = self.child(node, if has_digit(token) { WILDCARD } else { token });
            self.light(node);
        }
        node
    }
}

// Parse every line; return the template each line joined.
fn mine(lines: &[String], depth: usize, threshold: i64, t: &Tracer) -> Vec<usize> {
    let mut width = 0;
    for line in lines {
        width = width.max(split(line).len());
    }
    let mut miner = Miner::new(depth, threshold, width, t);
    t.set("threshold", format!("{threshold}%"));
    let mut joined = Vec::new();
    let count = lines.len();
    for (k, line) in lines.iter().enumerate() {
        t.set("line", format!("{} of {}: {}", k + 1, count, join(&split(line))));
        joined.push(miner.add(line));
    }
    let mut listing = t.symbol_list("templates");
    for k in 0..miner.templates() {
        listing.append(&format!("T{} ({}): {}", k + 1, miner.count(k), join(miner.template_tokens(k))));
    }
    t.note(format!("{} lines, {} templates at a threshold of {}%", count, miner.templates(), threshold));
    joined
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "Route");
    t.legend("done", "Agrees");
    t.legend("rejected", "Differs");
    t.legend("frontier", "Wildcard");
    let lines = input["lines"].as_string_vec();
    mine(&lines, input["depth"].as_usize(), input["threshold"].as_i64(), t);
}
