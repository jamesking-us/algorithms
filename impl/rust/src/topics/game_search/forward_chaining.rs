//! Forward and backward chaining: derive a goal from facts and if-then rules, from the facts up or from the goal down.

use algoviz::prelude::*;

/// Horn rules "if all of these, then that" over named symbols, drawn as an AND-OR graph.
/// Symbols are the first nodes, then one node per rule. Every premise has an arrow into its
/// rule, and every rule an arrow to its conclusion.
struct Rules {
    names: Vec<String>,
    premises: Vec<Vec<usize>>,
    conclusion: Vec<usize>,
    facts: Vec<usize>,
    is_fact: Vec<bool>,
    goal: usize,
}

impl Rules {
    fn new(input: &Json) -> Rules {
        let mut rules = Rules {
            names: Vec::new(),
            premises: Vec::new(),
            conclusion: Vec::new(),
            facts: Vec::new(),
            is_fact: Vec::new(),
            goal: 0,
        };
        for symbol in input["symbols"].as_array() {
            rules.names.push(symbol["label"].as_str().to_string());
        }
        for rule in input["rules"].as_array() {
            let mut premise = Vec::new();
            for name in rule["if"].as_array() {
                premise.push(rules.index(name.as_str()));
            }
            rules.premises.push(premise);
            let then = rules.index(rule["then"].as_str());
            rules.conclusion.push(then);
        }
        rules.is_fact = vec![false; rules.names.len()];
        for name in input["facts"].as_array() {
            let fact = rules.index(name.as_str());
            rules.facts.push(fact);
            rules.is_fact[fact] = true;
        }
        rules.goal = rules.index(input["goal"].as_str());
        rules
    }

    fn symbol_count(&self) -> usize {
        self.names.len()
    }

    fn rule_count(&self) -> usize {
        self.premises.len()
    }

    fn name(&self, symbol: usize) -> &str {
        &self.names[symbol]
    }

    /// The graph node of a rule.
    fn node(&self, rule: usize) -> usize {
        self.symbol_count() + rule
    }

    fn drawing(&self, input: &Json) -> Json {
        let mut nodes = Vec::new();
        let mut edges = Vec::new();
        for s in input["symbols"].as_array() {
            nodes.push(Json::object(vec![
                ("label", Json::from(s["label"].as_str())),
                ("x", Json::from(s["x"].as_f64())),
                ("y", Json::from(s["y"].as_f64())),
            ]));
        }
        for (r, rule) in input["rules"].as_array().iter().enumerate() {
            nodes.push(Json::object(vec![
                ("label", Json::from(format!("r{}", r + 1))),
                ("x", Json::from(rule["x"].as_f64())),
                ("y", Json::from(rule["y"].as_f64())),
            ]));
            for &p in &self.premises[r] {
                edges.push(Json::from(vec![p, self.node(r)]));
            }
            edges.push(Json::from(vec![self.node(r), self.conclusion[r]]));
        }
        Json::object(vec![("directed", Json::from(true)), ("nodes", Json::Array(nodes)), ("edges", Json::Array(edges))])
    }

    /// Mark the rules that derived a symbol, all the way down to the facts.
    fn show_proof(&self, graph: &TracedGraph, symbol: usize, used: &[Option<usize>]) {
        graph.mark_node(symbol, "path");
        let Some(r) = used[symbol] else {
            return; // a fact
        };
        graph.mark_edge(self.node(r), symbol, "path");
        graph.mark_node(self.node(r), "path");
        for &p in &self.premises[r] {
            graph.mark_edge(p, self.node(r), "path");
            self.show_proof(graph, p, used);
        }
    }

    fn index(&self, name: &str) -> usize {
        self.names.iter().position(|n| n == name).unwrap()
    }
}

/// Fire every rule whose premises are all known, until the goal is derived or nothing new follows.
/// Each rule keeps a count of its premises not yet known; the agenda holds symbols known to be
/// true but not yet used.
fn forward_chaining(rules: &Rules, graph: &TracedGraph, t: &Tracer) -> bool {
    let mut count: Vec<i64> = rules.premises.iter().map(|premise| premise.len() as i64).collect();
    for r in 0..rules.rule_count() {
        graph.set_value(rules.node(r), count[r]);
    }
    let mut known = vec![false; rules.names.len()];
    let mut used: Vec<Option<usize>> = vec![None; rules.names.len()]; // the rule that first derived each symbol
    let mut agenda = t.queue_of("agenda", "rules");
    for &fact in &rules.facts {
        agenda.push(fact);
        graph.mark_node(fact, "frontier");
    }
    while !agenda.is_empty() {
        let p = agenda.pop();
        if p == rules.goal {
            known[p] = true;
            t.note(format!("{} is on the agenda: the goal follows from the facts", rules.name(p)));
            rules.show_proof(graph, p, &used);
            return true;
        }
        if known[p] {
            continue;
        }
        known[p] = true;
        graph.mark_node(p, "done");
        for rule_node in graph.neighbors(p) {
            let r = rule_node - rules.symbol_count();
            count[r] -= 1;
            let left = count[r];
            graph.set_value(rule_node, left);
            if left == 0 {
                // Every premise is known: the rule fires and its conclusion joins the agenda.
                let q = rules.conclusion[r];
                graph.mark_node(rule_node, "done");
                graph.mark_edge(rule_node, q, "done");
                if used[q].is_none() && !rules.is_fact[q] {
                    used[q] = Some(r);
                }
                agenda.push(q);
                graph.mark_node(q, "frontier");
            }
        }
    }
    t.note(format!("The agenda is empty and {} was never derived: it does not follow", rules.name(rules.goal)));
    false
}

/// Work down from the goal: a symbol holds if it is a fact, or if some rule concludes it and
/// every premise of that rule holds. A symbol already being proved further up is not tried again.
struct BackwardChaining<'a> {
    rules: &'a Rules,
    graph: &'a TracedGraph,
    t: &'a Tracer,
    known: Vec<bool>,
    open: Vec<bool>, // symbols on the stack of goals
    goals: TracedStack<usize>,
    used: Vec<Option<usize>>, // the rule that proved each symbol
}

impl<'a> BackwardChaining<'a> {
    fn new(rules: &'a Rules, graph: &'a TracedGraph, t: &'a Tracer) -> BackwardChaining<'a> {
        let mut backward = BackwardChaining {
            rules,
            graph,
            t,
            known: vec![false; rules.names.len()],
            open: vec![false; rules.names.len()],
            goals: t.stack_of("goals", "rules"),
            used: vec![None; rules.names.len()],
        };
        for &fact in &rules.facts {
            backward.known[fact] = true;
            graph.mark_node(fact, "done");
        }
        backward
    }

    fn prove(&mut self, q: usize) -> bool {
        if self.known[q] {
            return true;
        }
        let rules = self.rules;
        let graph = self.graph;
        if self.open[q] {
            self.t.note(format!(
                "{} is already being proved further up: going round a loop proves nothing",
                rules.name(q)
            ));
            return false;
        }
        self.t.enter("prove", &[("goal", rules.name(q).into())]);
        self.open[q] = true;
        self.goals.push(q);
        graph.mark_node(q, "active");
        for r in 0..rules.rule_count() {
            if rules.conclusion[r] != q {
                continue;
            }
            graph.inspect(rules.node(r), q);
            graph.mark_node(rules.node(r), "frontier");
            let mut holds = true;
            for &p in &rules.premises[r] {
                if !self.prove(p) {
                    holds = false;
                    break;
                }
            }
            if holds {
                self.known[q] = true;
                self.used[q] = Some(r);
                graph.mark_node(rules.node(r), "done");
                graph.mark_edge(rules.node(r), q, "done");
                graph.mark_node(q, "done");
                break;
            }
            graph.mark_node(rules.node(r), "rejected");
        }
        if !self.known[q] {
            graph.mark_node(q, "rejected");
        }
        self.goals.pop();
        self.open[q] = false;
        self.t.exit();
        self.known[q]
    }
}

/// Whether the goal follows from the facts and rules, by the method the input names.
fn solve(input: &Json, t: &Tracer) -> bool {
    let rules = Rules::new(input);
    let graph = t.graph("rules", &rules.drawing(input));
    graph.mark_node(rules.goal, "target");
    if input["method"].as_str() == "forward" {
        return forward_chaining(&rules, &graph, t);
    }
    let mut backward = BackwardChaining::new(&rules, &graph, t);
    if backward.prove(rules.goal) {
        t.note(format!("{} is proved: the goal follows from the facts", rules.name(rules.goal)));
        rules.show_proof(&graph, rules.goal, &backward.used);
        return true;
    }
    t.note(format!("Every rule for {} failed: it does not follow", rules.name(rules.goal)));
    false
}

pub fn run(input: &Json, t: &Tracer) {
    solve(input, t);
}
