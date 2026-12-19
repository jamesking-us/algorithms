//! E-graphs and equality saturation: keep every form of an expression that the rewrite rules can reach
//! in one shared structure, instead of committing to one rewrite at a time, and then pick the cheapest.

use std::collections::BTreeMap;

use algoviz::prelude::*;

const UNKNOWN: i64 = 1_000_000; // the cost of a class no term has been found for yet

/// An expression or a pattern: an operator with arguments, or a leaf. A leaf whose name starts with
/// `?` is a pattern variable, which matches anything.
#[derive(Clone)]
struct Term {
    op: String,
    kids: Vec<Term>,
}

/// The term that starts at token `at`, which is left at the token after it.
fn read(tokens: &[String], at: &mut usize) -> Term {
    if *at >= tokens.len() || tokens[*at] == ")" {
        panic!("a term is missing");
    }
    if tokens[*at] != "(" {
        *at += 1;
        return Term { op: tokens[*at - 1].clone(), kids: Vec::new() };
    }
    if *at + 1 >= tokens.len() || tokens[*at + 1] == "(" || tokens[*at + 1] == ")" {
        panic!("an operator is missing");
    }
    let mut term = Term { op: tokens[*at + 1].clone(), kids: Vec::new() };
    *at += 2;
    while *at < tokens.len() && tokens[*at] != ")" {
        term.kids.push(read(tokens, at));
    }
    if *at == tokens.len() {
        panic!("a closing bracket is missing");
    }
    *at += 1;
    term
}

/// `(* a 2)` is a * 2: an operator and then its arguments, in brackets. A bare word is a leaf.
fn parse(source: &str) -> Term {
    let mut tokens = Vec::new();
    let mut word = String::new();
    for c in format!("{source} ").chars() {
        if c == ' ' || c == '(' || c == ')' {
            if !word.is_empty() {
                tokens.push(word.clone());
                word.clear();
            }
            if c != ' ' {
                tokens.push(c.to_string());
            }
        } else {
            word.push(c);
        }
    }
    let mut at = 0;
    let term = read(&tokens, &mut at);
    if at != tokens.len() {
        panic!("there is text after the end of the term");
    }
    term
}

fn show(term: &Term) -> String {
    if term.kids.is_empty() {
        return term.op.clone();
    }
    let mut text = String::new();
    for k in 0..term.kids.len() {
        let kid = &term.kids[k];
        if k > 0 {
            text += &format!(" {} ", term.op);
        }
        if kid.kids.is_empty() {
            text += &show(kid);
        } else {
            text += &format!("({})", show(kid));
        }
    }
    text
}

fn without_spaces(text: &str) -> String {
    text.chars().filter(|&c| c != ' ').collect()
}

fn same(a: &Term, b: &Term) -> bool {
    if a.op != b.op || a.kids.len() != b.kids.len() {
        return false;
    }
    for k in 0..a.kids.len() {
        if !same(&a.kids[k], &b.kids[k]) {
            return false;
        }
    }
    true
}

fn is_variable(pattern: &Term) -> bool {
    pattern.op.starts_with('?')
}

struct Rule {
    name: String,
    lhs: Term,
    rhs: Term,
}

/// What one operator costs; anything the table does not list, such as a leaf, costs 1.
fn cost_of(op: &str, costs: &Json) -> i64 {
    if costs.contains(op) { costs[op].as_i64() } else { 1 }
}

fn term_cost(term: &Term, costs: &Json) -> i64 {
    let mut cost = cost_of(&term.op, costs);
    for kid in &term.kids {
        cost += term_cost(kid, costs);
    }
    cost
}

/// The number of operators and leaves in a term.
fn term_size(term: &Term) -> i64 {
    let mut size = 1;
    for kid in &term.kids {
        size += term_size(kid);
    }
    size
}

// -- rewriting one term at a time ------------------------------------------------------

/// Whether the pattern fits the term, binding the pattern's variables in `bound`.
fn match_term(pattern: &Term, term: &Term, bound: &mut BTreeMap<String, Term>) -> bool {
    if is_variable(pattern) {
        if let Some(known) = bound.get(&pattern.op) {
            return same(known, term);
        }
        bound.insert(pattern.op.clone(), term.clone());
        return true;
    }
    if pattern.op != term.op || pattern.kids.len() != term.kids.len() {
        return false;
    }
    for k in 0..pattern.kids.len() {
        if !match_term(&pattern.kids[k], &term.kids[k], bound) {
            return false;
        }
    }
    true
}

fn substitute(pattern: &Term, bound: &BTreeMap<String, Term>) -> Term {
    if is_variable(pattern) {
        return bound[&pattern.op].clone();
    }
    let mut term = Term { op: pattern.op.clone(), kids: Vec::new() };
    for kid in &pattern.kids {
        term.kids.push(substitute(kid, bound));
    }
    term
}

/// Apply the rule at the first place it fits, looking at a term before its arguments.
fn rewrite_first(term: &Term, rule: &Rule) -> Option<Term> {
    let mut bound = BTreeMap::new();
    if match_term(&rule.lhs, term, &mut bound) {
        return Some(substitute(&rule.rhs, &bound));
    }
    for k in 0..term.kids.len() {
        if let Some(changed) = rewrite_first(&term.kids[k], rule) {
            let mut out = term.clone();
            out.kids[k] = changed;
            return Some(out);
        }
    }
    None
}

/// Rewrite destructively: at each step apply the first rule in the list that fits anywhere, and forget
/// the term it replaced. Stops when no rule fits or after `max_steps` steps.
fn greedy(mut term: Term, rules: &[Rule], max_steps: i64, t: &Tracer) -> Term {
    let mut strip = t.text("rewriting", without_spaces(&show(&term)));
    for step in 1..=max_steps {
        let mut changed = None;
        for rule in rules {
            changed = rewrite_first(&term, rule);
            if changed.is_some() {
                t.set("greedy step", format!("{step}: {}", rule.name));
                break;
            }
        }
        let Some(changed) = changed else {
            t.note(format!("No rule fits {}: rewriting one step at a time ends here", show(&term)));
            return term;
        };
        let size = strip.size();
        strip.splice(0, size, &without_spaces(&show(&changed)));
        term = changed;
    }
    t.note(format!("Stopped after {max_steps} steps with a rule still fitting"));
    term
}

// -- the e-graph -----------------------------------------------------------------------

/// The classes that the variables of a pattern stand for.
type Bindings = BTreeMap<String, usize>;

struct Match {
    rule: usize,
    cls: usize,
    bindings: Bindings,
}

/// E-nodes grouped into e-classes of equal terms.
///
/// E-node i has an operator and argument classes. `parent` is a union-find forest over the node
/// numbers: a class is named by the smallest node in it, and find(i) gives the class of node i.
/// `memo` maps an operator with its argument classes to the node that already stands for it, so the
/// same term is never stored twice (hash-consing).
struct EGraph<'a> {
    t: Tracer,
    costs: &'a Json,
    max_nodes: usize,
    op: Vec<String>,
    args: Vec<Vec<usize>>,
    parent: Vec<usize>,
    alive: Vec<bool>,  // false for a node that has become a copy of an earlier one
    shown: Vec<usize>, // the class each row of the table shows
    memo: BTreeMap<String, usize>,
    full: bool,
    table: TracedGrid,
}

impl<'a> EGraph<'a> {
    fn new(costs: &'a Json, max_nodes: usize, t: &Tracer) -> EGraph<'a> {
        EGraph {
            t: t.clone(),
            costs,
            max_nodes,
            op: Vec::new(),
            args: Vec::new(),
            parent: Vec::new(),
            alive: Vec::new(),
            shown: Vec::new(),
            memo: BTreeMap::new(),
            full: false,
            table: t.table("e-nodes", NO_LABELS, &["class", "cost"]),
        }
    }

    fn size(&self) -> usize {
        self.op.len()
    }

    fn find(&mut self, mut a: usize) -> usize {
        while self.parent[a] != a {
            self.parent[a] = self.parent[self.parent[a]];
            a = self.parent[a];
        }
        a
    }

    /// The class of the term `op(args)`, adding a node for it unless one exists. Returns None when the
    /// graph is full.
    fn add(&mut self, op: &str, args: &[usize]) -> Option<usize> {
        let key = self.key_of(op, args);
        if let Some(&known) = self.memo.get(&key) {
            return Some(self.find(known));
        }
        if self.size() == self.max_nodes {
            self.full = true;
            return None;
        }
        let node = self.size();
        let mut classes = Vec::new();
        let mut label = op.to_string();
        for &a in args {
            classes.push(self.find(a));
            let prefix = if classes.len() == 1 { String::new() } else { format!("{label} {op} ") };
            label = format!("{prefix}e{}", classes[classes.len() - 1]);
        }
        self.op.push(op.to_string());
        self.args.push(classes);
        self.parent.push(node);
        self.alive.push(true);
        self.shown.push(node);
        self.memo.insert(key, node);
        self.table.add_labelled_row(&format!("e{node}: {label}"));
        self.table.set(node, 0, node);
        Some(node)
    }

    fn add_term(&mut self, term: &Term) -> Option<usize> {
        let mut args = Vec::new();
        for kid in &term.kids {
            args.push(self.add_term(kid)?);
        }
        self.add(&term.op, &args)
    }

    /// Declare two classes equal. Returns false if they already were.
    fn unite(&mut self, a: usize, b: usize) -> bool {
        let a = self.find(a);
        let b = self.find(b);
        if a == b {
            return false;
        }
        self.parent[a.max(b)] = a.min(b);
        for node in 0..self.size() {
            let cls = self.find(node);
            if self.shown[node] != cls {
                self.shown[node] = cls;
                self.table.set(node, 0, cls);
            }
        }
        true
    }

    /// Restore the invariant after unions: two nodes with the same operator and equal argument classes
    /// are the same term, so their classes are merged and the later node is retired.
    fn rebuild(&mut self) {
        let mut changed = true;
        while changed {
            changed = false;
            let mut memo: BTreeMap<String, usize> = BTreeMap::new();
            for node in 0..self.size() {
                if !self.alive[node] {
                    continue;
                }
                let op = self.op[node].clone();
                let args = self.args[node].clone();
                let key = self.key_of(&op, &args);
                let Some(&known) = memo.get(&key) else {
                    memo.insert(key, node);
                    continue;
                };
                self.alive[node] = false;
                self.table.mark(node, 0, "rejected");
                if self.unite(known, node) {
                    changed = true;
                }
            }
            self.memo = memo;
        }
    }

    /// Every way the pattern fits some term of the class, as bindings of its variables to classes.
    fn find_matches(&mut self, pattern: &Term, cls: usize, bound: &Bindings) -> Vec<Bindings> {
        let cls = self.find(cls);
        if is_variable(pattern) {
            if let Some(&known) = bound.get(&pattern.op) {
                return if self.find(known) == cls { vec![bound.clone()] } else { Vec::new() };
            }
            let mut extended = bound.clone();
            extended.insert(pattern.op.clone(), cls);
            return vec![extended];
        }
        let mut found = Vec::new();
        for node in 0..self.size() {
            if !self.alive[node] || self.find(node) != cls {
                continue;
            }
            if self.op[node] != pattern.op || self.args[node].len() != pattern.kids.len() {
                continue;
            }
            let mut partial = vec![bound.clone()];
            for k in 0..pattern.kids.len() {
                let mut extended = Vec::new();
                for bindings in &partial {
                    let arg = self.args[node][k];
                    let more = self.find_matches(&pattern.kids[k], arg, bindings);
                    extended.extend(more);
                }
                partial = extended;
            }
            found.extend(partial);
        }
        found
    }

    /// Add the pattern with its variables filled in. Returns its class, or None if the graph is full.
    fn instantiate(&mut self, pattern: &Term, bound: &Bindings) -> Option<usize> {
        if is_variable(pattern) {
            return Some(bound[&pattern.op]);
        }
        let mut args = Vec::new();
        for kid in &pattern.kids {
            args.push(self.instantiate(kid, bound)?);
        }
        self.add(&pattern.op, &args)
    }

    /// Apply every rule everywhere it fits, adding the result beside what it matched instead of in its
    /// place, until a round adds nothing. Returns false if a limit stopped it first.
    fn saturate(&mut self, rules: &[Rule], rule_table: &mut TracedGrid, max_iterations: i64) -> bool {
        let mut merges = vec![0i64; rules.len()];
        let mut shown: Vec<Option<i64>> = vec![None; rules.len()];
        for iteration in 1..=max_iterations {
            self.t.set("iteration", iteration);
            let mut matches = Vec::new();
            for r in 0..rules.len() {
                let mut count = 0;
                for cls in 0..self.size() {
                    if self.find(cls) == cls {
                        for bindings in self.find_matches(&rules[r].lhs, cls, &Bindings::new()) {
                            matches.push(Match { rule: r, cls, bindings });
                            count += 1;
                        }
                    }
                }
                if shown[r] != Some(count) {
                    shown[r] = Some(count);
                    rule_table.set(r, 0, count);
                }
            }
            let before = self.size();
            let mut merged = false;
            for found in &matches {
                // all matches were found before anything is changed
                let Some(result) = self.instantiate(&rules[found.rule].rhs, &found.bindings) else {
                    break;
                };
                if self.unite(found.cls, result) {
                    merged = true;
                    merges[found.rule] += 1;
                    rule_table.set(found.rule, 1, merges[found.rule]);
                }
            }
            self.rebuild();
            self.t.set("e-nodes", self.size());
            if self.full {
                return false;
            }
            if self.size() == before && !merged {
                return true;
            }
        }
        false
    }

    /// The cheapest term of a class. The cost of a node is its operator's cost plus the cost of the
    /// cheapest term of each argument class; repeat until no class gets cheaper.
    fn extract(&mut self, root: usize) -> Term {
        let n = self.size();
        let mut best = vec![UNKNOWN; n]; // by class: the cost of its cheapest term, and the node at its top
        let mut choice: Vec<usize> = vec![0; n];
        let mut node_cost = vec![UNKNOWN; n];
        let mut changed = true;
        while changed {
            changed = false;
            for node in 0..n {
                if !self.alive[node] {
                    continue;
                }
                let mut cost = cost_of(&self.op[node], self.costs);
                for k in 0..self.args[node].len() {
                    let arg = self.args[node][k];
                    let cls = self.find(arg);
                    cost = UNKNOWN.min(cost + best[cls]);
                }
                node_cost[node] = cost;
                let cls = self.find(node);
                if cost < best[cls] {
                    best[cls] = cost;
                    choice[cls] = node;
                    changed = true;
                }
            }
        }
        for node in 0..n {
            if self.alive[node] && node_cost[node] < UNKNOWN {
                self.table.set(node, 1, node_cost[node]);
            }
        }
        let cls = self.find(root);
        self.build(cls, &choice)
    }

    fn key_of(&mut self, op: &str, args: &[usize]) -> String {
        let mut key = format!("{op}(");
        for k in 0..args.len() {
            if k > 0 {
                key += ",";
            }
            key += &self.find(args[k]).to_string();
        }
        key + ")"
    }

    fn build(&mut self, cls: usize, choice: &[usize]) -> Term {
        let node = choice[cls];
        self.table.mark(node, 1, "path");
        let mut term = Term { op: self.op[node].clone(), kids: Vec::new() };
        for k in 0..self.args[node].len() {
            let arg = self.args[node][k];
            let arg_cls = self.find(arg);
            term.kids.push(self.build(arg_cls, choice));
        }
        term
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("rejected", "Copy of an earlier node");
    t.legend("path", "In the cheapest term");
    let expression = parse(input["expression"].as_str());
    let mut rules = Vec::new();
    let mut rule_labels = Vec::new();
    for rule in input["rules"].as_array() {
        let rule = Rule {
            name: rule["name"].as_str().to_string(),
            lhs: parse(rule["lhs"].as_str()),
            rhs: parse(rule["rhs"].as_str()),
        };
        rule_labels.push(format!("{}: {} => {}", rule.name, show(&rule.lhs), show(&rule.rhs)));
        rules.push(rule);
    }
    let costs = &input["costs"];
    let max_nodes = input["max_nodes"].as_i64();
    if term_size(&expression) > max_nodes {
        panic!("max_nodes is too small to hold the expression");
    }
    let mut rule_table = t.table("rules", &rule_labels, &["matches", "merges"]);
    t.set("start cost", term_cost(&expression, costs));
    let stuck = greedy(expression.clone(), &rules, input["max_greedy_steps"].as_i64(), t);
    t.set("greedy cost", term_cost(&stuck, costs));

    let mut graph = EGraph::new(costs, max_nodes as usize, t);
    let root = graph.add_term(&expression).unwrap();
    let saturated = graph.saturate(&rules, &mut rule_table, input["max_iterations"].as_i64());
    if saturated {
        t.note(format!(
            "A whole round added nothing: the e-graph is saturated with {} e-nodes, and holds every form the rules \
             can reach",
            graph.size()
        ));
    } else {
        t.note(format!(
            "Stopped at the limit with {} e-nodes and rules still adding more: the answer is the best form found so \
             far, not the best there is",
            graph.size()
        ));
    }
    let best = graph.extract(root);
    t.set("best", show(&best));
    t.set("best cost", term_cost(&best, costs));
}
