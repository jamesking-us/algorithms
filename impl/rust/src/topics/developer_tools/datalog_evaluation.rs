//! Datalog evaluation: derive everything that follows from facts and rules, bottom-up. Naive evaluation
//! applies every rule to all facts each round; semi-naive evaluation only joins with the facts that are new.

use algoviz::prelude::*;

/// relation(term, ...). A term is the number of a constant, or -1 - v for variable number v.
#[derive(Clone)]
struct Atom {
    relation: usize,
    terms: Vec<i64>,
}

/// head :- body. Every variable of the head also appears in the body.
struct Rule {
    head: Atom,
    body: Vec<Atom>,
    variables: usize,
}

type Fact = Vec<i64>;

/// relation(term, ...) as text.
fn text(source: &Json) -> String {
    let mut terms = String::new();
    for k in 1..source.len() {
        if k > 1 {
            terms += ", ";
        }
        terms += source[k].as_str();
    }
    format!("{}({terms})", source[0].as_str())
}

fn var(term: i64) -> usize {
    (-1 - term) as usize
}

/// Facts and rules about the functions of a call graph.
///
/// Constants are the nodes of the graph and an edge u -> v is the fact edge_relation(u, v). facts[r]
/// lists the tuples of relation r in the order they were added; a relation is derived if it is the
/// head of some rule. Derived relations with two columns are shown as tables, those with one column
/// as marks on the nodes.
struct Engine<'a> {
    graph: &'a TracedGraph,
    t: &'a Tracer,
    n: usize,
    relations: Vec<String>,
    arity: Vec<usize>,
    base: Vec<Vec<Fact>>, // the facts given, by relation
    edge_relation: usize,
    rules: Vec<Rule>,
    query_names: Vec<String>, // the variables of the query
    query: Atom,
    table_of: Vec<Option<usize>>, // the table that shows each relation
    tables: Vec<TracedGrid>,
    facts: Vec<Vec<Fact>>,
    rounds_shown: i64,
    rule_text: Vec<String>,
    firings: Option<TracedGrid>,
}

impl<'a> Engine<'a> {
    fn new(graph: &'a TracedGraph, input: &Json, t: &'a Tracer) -> Engine<'a> {
        let mut engine = Engine {
            graph,
            t,
            n: graph.size(),
            relations: Vec::new(),
            arity: Vec::new(),
            base: Vec::new(),
            edge_relation: 0,
            rules: Vec::new(),
            query_names: Vec::new(),
            query: Atom { relation: 0, terms: Vec::new() },
            table_of: Vec::new(),
            tables: Vec::new(),
            facts: Vec::new(),
            rounds_shown: 0,
            rule_text: Vec::new(),
            firings: None,
        };
        engine.firings = Some(engine.read(input));
        engine
    }

    fn firings(&mut self) -> &mut TracedGrid {
        self.firings.as_mut().unwrap()
    }

    /// Apply the rules round after round until a round derives nothing new. Returns the number of rule
    /// firings.
    ///
    /// Naive: every body atom ranges over all facts known at the start of the round. Semi-naive: a rule
    /// is run once for each body atom, with that atom restricted to the facts derived in the round
    /// before, the atoms before it over all facts and the atoms after it over the older facts only, so
    /// that no combination of facts is ever joined twice.
    fn evaluate(&mut self, semi_naive: bool, column: usize) -> i64 {
        self.facts = self.base.clone();
        let mut old = vec![0usize; self.relations.len()]; // facts numbered below old[r] were known before the last round
        let mut total = 0;
        let mut round = 0;
        loop {
            round += 1;
            self.t.set("round", round);
            let known: Vec<usize> = self.facts.iter().map(|facts| facts.len()).collect();
            let mut fresh: Vec<Vec<Fact>> = vec![Vec::new(); self.relations.len()];
            let mut count = 0;
            for i in 0..self.rules.len() {
                let atoms = self.rules[i].body.len();
                if !semi_naive {
                    let ranges: Vec<(usize, usize)> =
                        self.rules[i].body.iter().map(|atom| (0, known[atom.relation])).collect();
                    for values in self.matches(&self.rules[i], &ranges) {
                        count += 1;
                        self.fire(i, &values, round, &mut fresh, column > 0);
                    }
                    continue;
                }
                for fresh_atom in 0..atoms {
                    let mut ranges = Vec::new();
                    for k in 0..atoms {
                        let r = self.rules[i].body[k].relation;
                        if k < fresh_atom {
                            ranges.push((0, known[r]));
                        } else if k == fresh_atom {
                            ranges.push((old[r], known[r]));
                        } else {
                            ranges.push((0, old[r]));
                        }
                    }
                    for values in self.matches(&self.rules[i], &ranges) {
                        count += 1;
                        self.fire(i, &values, round, &mut fresh, column > 0);
                    }
                }
            }
            self.record(round, column, count);
            total += count;
            let mut added = 0;
            for r in 0..self.relations.len() {
                old[r] = known[r];
                self.facts[r].extend(fresh[r].iter().cloned());
                added += fresh[r].len();
            }
            if added == 0 {
                break;
            }
        }
        self.t.set("round", Json::Null);
        total
    }

    /// The facts that fit the query, as the values of its variables.
    fn answer(&self) -> Vec<String> {
        let mut answers = Vec::new();
        for fact in &self.facts[self.query.relation] {
            let mut values = vec![-1i64; self.query_names.len()];
            let mut fits = true;
            for position in 0..fact.len() {
                let term = self.query.terms[position];
                if term >= 0 {
                    fits = fits && term == fact[position];
                } else if values[var(term)] == -1 {
                    values[var(term)] = fact[position];
                } else {
                    fits = fits && values[var(term)] == fact[position];
                }
            }
            if !fits {
                continue;
            }
            if let Some(table) = self.table_of[self.query.relation] {
                self.tables[table].mark(fact[0], fact[1], "path");
            }
            if !values.is_empty() {
                self.graph.mark_node(values[0], "path");
            }
            let mut names = String::new();
            for k in 0..values.len() {
                if k > 0 {
                    names += " ";
                }
                names += self.graph.label(values[k]);
            }
            answers.push(names);
        }
        answers
    }

    /// Read the facts, the rules and the query, show the given facts about single functions, and make a
    /// table for every derived relation between two functions and one for the counts of rule firings.
    fn read(&mut self, input: &Json) -> TracedGrid {
        let graph = self.graph;
        self.edge_relation = self.relation(input["edge_relation"].as_str(), 2);
        for edge in graph.edges() {
            let fact = vec![edge.u as i64, edge.v as i64];
            if !self.base[self.edge_relation].contains(&fact) {
                self.base[self.edge_relation].push(fact);
            }
        }
        for fact in input["facts"].as_array() {
            let r = self.relation(fact[0].as_str(), fact.len() - 1);
            let mut constants = Fact::new();
            for k in 1..fact.len() {
                constants.push(self.constant(fact[k].as_str()));
            }
            if !self.base[r].contains(&constants) {
                // a relation is a set: a fact given twice counts once
                self.base[r].push(constants);
            }
        }
        for spec in input["rules"].as_array() {
            let mut names = Vec::new();
            let mut body = Vec::new();
            let mut parts = String::new();
            for part in spec["body"].as_array() {
                body.push(self.atom(part, &mut names));
                if !parts.is_empty() {
                    parts += ", ";
                }
                parts += &text(part);
            }
            let bound = names.len();
            let head = self.atom(&spec["head"], &mut names);
            if names.len() > bound {
                panic!("a variable of the head must appear in the body");
            }
            self.rules.push(Rule { head, body, variables: names.len() });
            self.rule_text.push(format!("{} :- {parts}", text(&spec["head"])));
        }
        let mut query_names = Vec::new();
        self.query = self.atom(&input["query"], &mut query_names);
        self.query_names = query_names;
        let mut derived = vec![false; self.relations.len()];
        for rule in &self.rules {
            derived[rule.head.relation] = true;
        }
        let labels: Vec<String> = (0..self.n).map(|u| graph.label(u).to_string()).collect();
        self.table_of = vec![None; self.relations.len()];
        for r in 0..self.relations.len() {
            if derived[r] && self.arity[r] == 2 {
                self.table_of[r] = Some(self.tables.len());
                self.tables.push(self.t.table(&self.relations[r], &labels, &labels));
            }
            if !derived[r] && self.arity[r] == 1 {
                for fact in &self.base[r] {
                    graph.mark_node(fact[0], "target");
                }
            }
        }
        let methods = input["methods"].as_string_vec();
        self.t.table("rule firings", NO_LABELS, &methods)
    }

    fn relation(&mut self, name: &str, arity: usize) -> usize {
        let r = match self.relations.iter().position(|n| n == name) {
            Some(r) => r,
            None => {
                self.relations.push(name.to_string());
                self.arity.push(arity);
                self.base.push(Vec::new());
                self.relations.len() - 1
            }
        };
        if self.arity[r] != arity {
            panic!("{name} is used with {arity} and with {} terms", self.arity[r]);
        }
        r
    }

    fn constant(&self, name: &str) -> i64 {
        for u in 0..self.n {
            if self.graph.label(u) == name {
                return u as i64;
            }
        }
        panic!("{name} is not a function of the graph");
    }

    /// An atom from ["reaches", "X", "wipe"]: a term that starts with a capital is a variable.
    fn atom(&mut self, source: &Json, names: &mut Vec<String>) -> Atom {
        let mut terms = Vec::new();
        for k in 1..source.len() {
            let term = source[k].as_str();
            if term.as_bytes()[0].is_ascii_uppercase() {
                if !names.iter().any(|n| n == term) {
                    names.push(term.to_string());
                }
                terms.push(-1 - names.iter().position(|n| n == term).unwrap() as i64);
            } else {
                terms.push(self.constant(term));
            }
        }
        Atom { relation: self.relation(source[0].as_str(), source.len() - 1), terms }
    }

    /// Every way to satisfy the body of a rule, as the values of its variables. Body atom k may only use
    /// the facts of its relation numbered ranges[k].0 up to ranges[k].1.
    fn matches(&self, rule: &Rule, ranges: &[(usize, usize)]) -> Vec<Vec<i64>> {
        let mut partial = vec![vec![-1i64; rule.variables]];
        for k in 0..rule.body.len() {
            let atom = &rule.body[k];
            let mut extended = Vec::new();
            for binding in &partial {
                for index in ranges[k].0..ranges[k].1 {
                    let fact = &self.facts[atom.relation][index];
                    let mut values = binding.clone();
                    let mut fits = true;
                    let mut position = 0;
                    while position < fact.len() && fits {
                        let term = atom.terms[position];
                        if term >= 0 {
                            fits = term == fact[position];
                        } else if values[var(term)] == -1 {
                            values[var(term)] = fact[position];
                        } else {
                            fits = values[var(term)] == fact[position];
                        }
                        position += 1;
                    }
                    if fits {
                        extended.push(values);
                    }
                }
            }
            partial = extended;
        }
        partial
    }

    /// One firing: the body is satisfied, so the head follows. It is new only if it is neither a known
    /// fact nor already derived in this round.
    fn fire(&mut self, rule: usize, values: &[i64], round: i64, fresh: &mut [Vec<Fact>], again: bool) {
        let rule = &self.rules[rule];
        for atom in &rule.body {
            if atom.relation == self.edge_relation {
                let edge = ground(atom, values);
                self.graph.inspect(edge[0], edge[1]);
                break;
            }
        }
        let r = rule.head.relation;
        let fact = ground(&rule.head, values);
        let table = self.table_of[r];
        if self.facts[r].contains(&fact) || fresh[r].contains(&fact) {
            if let Some(table) = table {
                self.tables[table].get(fact[0], fact[1]); // derived before: this firing was wasted work
            }
            return;
        }
        fresh[r].push(fact.clone());
        if let Some(table) = table {
            if again {
                self.tables[table].mark(fact[0], fact[1], "done");
            } else {
                self.tables[table].set(fact[0], fact[1], round);
            }
        } else if self.arity[r] == 1 {
            self.graph.mark_node(fact[0], "frontier");
        }
    }

    /// Write the number of firings of a round into the table of counts.
    fn record(&mut self, round: i64, column: usize, count: i64) {
        if round > self.rounds_shown {
            self.firings().add_labelled_row(&format!("round {round}"));
            self.rounds_shown = round;
        }
        self.firings().set(round - 1, column, count);
    }
}

/// The constants an atom stands for once its variables have values.
fn ground(atom: &Atom, values: &[i64]) -> Fact {
    atom.terms.iter().map(|&term| if term >= 0 { term } else { values[var(term)] }).collect()
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "Derived fact about the function");
    t.legend("done", "Derived again by the second method");
    t.legend("path", "Answers the query");
    let graph = t.graph("functions", &input["functions"]);
    let mut engine = Engine::new(&graph, input, t);
    for fact in input["facts"].as_array() {
        if fact.len() == 2 {
            t.legend("target", &format!("{} (given)", fact[0].as_str()));
            break;
        }
    }
    for k in 0..engine.rule_text.len() {
        t.set(format!("rule {}", k + 1), engine.rule_text[k].as_str());
    }
    let methods = input["methods"].as_string_vec();
    let mut totals = Vec::new();
    for column in 0..methods.len() {
        if column > 0 {
            t.note(format!(
                "The same facts and rules again, this time {}: a cell is marked when its fact is derived",
                methods[column]
            ));
        }
        totals.push(engine.evaluate(methods[column] == "semi-naive", column));
    }
    let row = engine.firings().add_labelled_row("total");
    for column in 0..totals.len() {
        engine.firings().set(row, column, totals[column]);
    }
    let answers = engine.answer();
    let query = text(&input["query"]);
    if answers.is_empty() {
        t.note(format!("{query} holds for nothing"));
    } else if answers[0].is_empty() {
        t.note(format!("{query} holds"));
    } else {
        t.note(format!("{query} holds for {}", answers.join(", ")));
    }
    if totals.len() == 2 {
        t.note(format!(
            "Both methods derive the same facts in the same rounds: {} fired rules {} times, {} {} times",
            methods[0], totals[0], methods[1], totals[1]
        ));
    }
}
