//! Prolog-style resolution (SLD): answer a query against facts and rules by taking the first goal, trying
//! each clause whose head unifies with it in the order written, replacing the goal by that clause's body,
//! and going back to the most recent untried clause whenever a goal cannot be resolved.

use std::collections::HashMap;

use algoviz::prelude::*;

type Atom = Vec<String>; // a predicate name followed by its arguments, each a constant or a variable
type Rule = Vec<Atom>; // a head followed by the atoms of its body

/// Variables start with a capital letter, as in Prolog; anything else is a constant.
fn is_variable(term: &str) -> bool {
    term.as_bytes()[0].is_ascii_uppercase()
}

fn atom_text(atom: &Atom) -> String {
    let mut text = format!("{}(", atom[0]);
    for k in 1..atom.len() {
        if k > 1 {
            text += ", ";
        }
        text += &atom[k];
    }
    text + ")"
}

fn atoms_text(atoms: &[Atom], from: usize) -> String {
    let mut text = String::new();
    for k in from..atoms.len() {
        if k > from {
            text += ", ";
        }
        text += &atom_text(&atoms[k]);
    }
    text
}

fn clause_text(clause: &Rule) -> String {
    if clause.len() == 1 {
        return format!("{}.", atom_text(&clause[0]));
    }
    format!("{} :- {}.", atom_text(&clause[0]), atoms_text(clause, 1))
}

fn clause_labels(program: &[Rule]) -> Vec<String> {
    program.iter().enumerate().map(|(k, clause)| format!("{}: {}", k + 1, clause_text(clause))).collect()
}

fn query_variables(query: &[Atom]) -> Vec<String> {
    let mut variables: Vec<String> = Vec::new();
    for atom in query {
        for term in &atom[1..] {
            let seen = variables.contains(term);
            if is_variable(term) && !seen {
                variables.push(term.clone());
            }
        }
    }
    variables
}

/// A program, a substitution built up by unification, and the trail that lets it be undone.
struct Resolution<'a> {
    program: &'a [Rule],
    depth_limit: i64,
    step_limit: i64,
    t: &'a Tracer,
    binding: HashMap<String, String>, // what each bound variable stands for
    bound: Vec<String>,               // the variables bound so far, in order, so that binding can be undone
    variables: Vec<String>,
    uses: Vec<i64>,
    clauses: TracedGrid,
    pending: TracedSymbolStack, // the goals still to prove, the next one on top
    steps: i64,                 // clause heads tried against a goal
    stopped: String,            // why the search was cut short, if it was
    answers: i64,
    trail: TracedSymbolStack,
    found: TracedGrid,
}

impl<'a> Resolution<'a> {
    fn new(program: &'a [Rule], query: &[Atom], depth_limit: i64, step_limit: i64, t: &'a Tracer) -> Resolution<'a> {
        let variables = query_variables(query);
        let clauses = t.table("program", &clause_labels(program), &["used"]);
        let pending = t.symbol_stack("goals");
        let trail = t.symbol_stack("bindings");
        let columns = if variables.is_empty() { vec!["proved".to_string()] } else { variables.clone() };
        let found = t.table("answers", NO_LABELS, &columns);
        Resolution {
            program,
            depth_limit,
            step_limit,
            t,
            binding: HashMap::new(),
            bound: Vec::new(),
            variables,
            uses: vec![0; program.len()],
            clauses,
            pending,
            steps: 0,
            stopped: String::new(),
            answers: 0,
            trail,
            found,
        }
    }

    /// Prove the goals in order, depth first, recording an answer each time none are left.
    /// The stack on screen holds the same goals, the first of them on top.
    fn solve(&mut self, goals: &[Atom], depth: i64) {
        if goals.is_empty() {
            self.record_answer();
            return;
        }
        let goal = self.resolved(&goals[0]);
        self.pending.pop();
        self.t.set("goal", atom_text(&goal));
        if depth > self.depth_limit {
            self.stopped = format!(
                "Stopped {} goals deep: {} keeps calling itself with nothing new known. Prolog would go on until it \
                 ran out of memory",
                depth, goal[0]
            );
            return;
        }
        let program = self.program;
        for (k, clause) in program.iter().enumerate() {
            if clause[0][0] != goal[0] || clause[0].len() != goal.len() {
                continue; // another predicate: Prolog's index never looks at it
            }
            if self.steps >= self.step_limit {
                self.stopped = format!("Stopped after {} resolution steps", self.steps);
                return;
            }
            self.steps += 1;
            let fresh = renamed(clause, depth);
            let mark = self.bound.len();
            self.clauses.get(k, 0);
            if self.unify(&goal, &fresh[0]) {
                self.uses[k] += 1;
                self.clauses.set(k, 0, self.uses[k]);
                // The goal is replaced by the clause's body, with what is known so far filled in.
                let mut body = Vec::new();
                for atom in &fresh[1..] {
                    body.push(self.resolved(atom));
                }
                for atom in body.iter().rev() {
                    self.pending.push(&atom_text(atom));
                }
                let mut rest = body.clone();
                rest.extend(goals[1..].iter().cloned());
                self.solve(&rest, depth + 1);
                if !self.stopped.is_empty() {
                    return;
                }
                // Back here for another way to prove the goal: take the body off again.
                for _ in 0..body.len() {
                    self.pending.pop();
                }
                self.t.set("goal", atom_text(&goal));
            }
            self.undo(mark);
        }
        // No clause is left for this goal: put it back and fail back to the choice made before it.
        self.t.note(format!("No clause is left for {}: go back to the choice before it", atom_text(&goal)));
        self.pending.push(&atom_text(&goals[0]));
    }

    /// Follow the substitution from a variable to what it stands for now.
    fn walk(&self, term: &str) -> String {
        let mut term = term.to_string();
        while let Some(next) = self.binding.get(&term) {
            term = next.clone();
        }
        term
    }

    /// An atom with the substitution applied to its arguments.
    fn resolved(&self, atom: &Atom) -> Atom {
        let mut result = vec![atom[0].clone()];
        for term in &atom[1..] {
            result.push(self.walk(term));
        }
        result
    }

    fn bind(&mut self, variable: &str, term: &str) {
        self.binding.insert(variable.to_string(), term.to_string());
        self.bound.push(variable.to_string());
        self.trail.push(&format!("{variable} = {term}"));
    }

    /// Forget every binding made since `length` variables were bound.
    fn undo(&mut self, length: usize) {
        while self.bound.len() > length {
            let variable = self.bound.pop().unwrap();
            self.binding.remove(&variable);
            self.trail.pop();
        }
    }

    /// Make a goal and a clause head equal by binding variables, if that is possible.
    /// Bindings made before a mismatch is found are left for the caller to undo.
    fn unify(&mut self, goal: &Atom, head: &Atom) -> bool {
        if goal[0] != head[0] || goal.len() != head.len() {
            return false;
        }
        for k in 1..goal.len() {
            let a = self.walk(&goal[k]);
            let b = self.walk(&head[k]);
            if a == b {
                continue;
            }
            if is_variable(&b) {
                self.bind(&b, &a);
            } else if is_variable(&a) {
                self.bind(&a, &b);
            } else {
                return false; // two different constants
            }
        }
        true
    }

    fn record_answer(&mut self) {
        self.answers += 1;
        let row = self.found.add_labelled_row(&format!("answer {}", self.answers));
        if self.variables.is_empty() {
            self.found.set_text(row, 0, "yes");
            self.t.note("Nothing is left to prove: the query holds. Go back for other proofs");
            return;
        }
        let mut shown = String::new();
        for k in 0..self.variables.len() {
            let value = self.walk(&self.variables[k]);
            self.found.set_text(row, k, &value);
            if k > 0 {
                shown += ", ";
            }
            shown += &format!("{} = {}", self.variables[k], value);
        }
        self.t.note(format!("Nothing is left to prove: {shown}. Go back for more answers"));
    }
}

/// A copy of a clause with variables of its own: X becomes X1 at the first step of a derivation,
/// X2 at the second, and so on. No two steps of one derivation share a depth, so none share a name.
fn renamed(clause: &Rule, depth: i64) -> Rule {
    let mut fresh = Vec::new();
    for atom in clause {
        let mut copy = vec![atom[0].clone()];
        for term in &atom[1..] {
            copy.push(if is_variable(term) { format!("{term}{depth}") } else { term.clone() });
        }
        fresh.push(copy);
    }
    fresh
}

fn atoms_of(json: &Json) -> Vec<Atom> {
    json.as_array().iter().map(|atom| atom.as_string_vec()).collect()
}

/// Run a query: its answers go to the table, and the last note says how the search ended.
fn answer(input: &Json, t: &Tracer) {
    let program: Vec<Rule> = input["program"].as_array().iter().map(atoms_of).collect();
    let query = atoms_of(&input["query"]);
    let mut search = Resolution::new(&program, &query, input["depth_limit"].as_i64(), input["step_limit"].as_i64(), t);
    t.note(format!("Query: {}?", atoms_text(&query, 0)));
    for atom in query.iter().rev() {
        search.pending.push(&atom_text(atom));
    }
    search.solve(&query, 1);
    if search.stopped.is_empty() {
        t.set("goal", Json::Null);
    }
    t.set("steps", search.steps);
    if !search.stopped.is_empty() {
        t.note(&search.stopped);
    } else if search.answers == 0 {
        t.note("Every clause has been tried and none led to a proof: the answer is no");
    } else {
        t.note(format!(
            "No clause is left to try: {}{} in all",
            search.answers,
            if search.answers == 1 { " answer" } else { " answers" }
        ));
    }
}

pub fn run(input: &Json, t: &Tracer) {
    answer(input, t);
}
