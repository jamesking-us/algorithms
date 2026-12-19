//! DPLL: decide whether a formula in conjunctive normal form can be made true, by guessing and propagating.

use algoviz::prelude::*;

type Clause = Vec<i64>;

fn literal_text(literal: i64) -> String {
    if literal > 0 { format!("x{literal}") } else { format!("¬x{}", -literal) }
}

fn clause_text(clause: &Clause) -> String {
    let mut text = String::new();
    for (i, &literal) in clause.iter().enumerate() {
        if i > 0 {
            text += " ∨ ";
        }
        text += &literal_text(literal);
    }
    text
}

fn variable_names(variables: usize) -> Vec<String> {
    (1..=variables).map(|v| format!("x{v}")).collect()
}

/// The table of clauses: a row for every clause and a column for every variable, holding +1 or -1
/// where the variable occurs.
fn clause_table(variables: usize, clauses: &[Clause]) -> Json {
    let mut rows = Vec::new();
    let mut labels = Vec::new();
    for clause in clauses {
        let mut row = vec![Json::Null; variables];
        for &literal in clause {
            row[(literal.unsigned_abs() - 1) as usize] = Json::from(if literal > 0 { 1 } else { -1 });
        }
        rows.push(Json::Array(row));
        labels.push(clause_text(clause));
    }
    Json::object(vec![
        ("values", Json::Array(rows)),
        ("row_labels", Json::from(labels)),
        ("col_labels", Json::from(variable_names(variables))),
    ])
}

/// A formula over variables x1..xn: every clause must have at least one true literal.
/// A literal is a variable number, negative for "not".
struct Dpll<'a> {
    variables: usize,
    clauses: &'a [Clause],
    t: &'a Tracer,
    occurs: Vec<Vec<usize>>, // the clauses each variable is in
    table: TracedGrid,
    assignment: TracedGrid,
    trail: TracedStack<i64>,
    value: Vec<i64>, // +1 true, -1 false, 0 not yet decided
    decisions: i64,
    conflicts: i64,
}

impl<'a> Dpll<'a> {
    fn new(variables: usize, clauses: &'a [Clause], t: &'a Tracer) -> Dpll<'a> {
        let mut occurs = vec![Vec::new(); variables + 1];
        let table = t.grid("clauses", &clause_table(variables, clauses));
        let assignment = t.table("assignment", &["value"], &variable_names(variables));
        let trail = t.stack("trail");
        for (c, clause) in clauses.iter().enumerate() {
            for &literal in clause {
                occurs[literal.unsigned_abs() as usize].push(c);
            }
        }
        Dpll {
            variables,
            clauses,
            t,
            occurs,
            table,
            assignment,
            trail,
            value: vec![0; variables + 1],
            decisions: 0,
            conflicts: 0,
        }
    }

    /// Propagate, then guess a variable both ways in turn, backtracking from conflicts.
    fn solve(&mut self) -> bool {
        if !self.propagate() {
            return false;
        }
        let mut undecided = 0;
        for c in 0..self.clause_count() {
            if !self.satisfied(c) {
                undecided = self.open_literals(c)[0].abs(); // a variable of the first open clause
                break;
            }
        }
        if undecided == 0 {
            return true; // every clause is satisfied
        }
        for literal in [undecided, -undecided] {
            let depth = self.trail.size();
            self.decisions += 1;
            self.t.set("decisions", self.decisions);
            self.t.note(format!("Guess x{} = {}", undecided, if literal > 0 { "true" } else { "false" }));
            self.assign(literal, true);
            if self.solve() {
                return true;
            }
            self.undo(depth);
        }
        false
    }

    fn clause_count(&self) -> usize {
        self.clauses.len()
    }

    fn clause(&self, c: usize) -> &'a Clause {
        &self.clauses[c]
    }

    /// +1 if the literal is true, -1 if it is false, 0 if its variable is undecided.
    fn literal_value(&self, literal: i64) -> i64 {
        let v = self.value[literal.unsigned_abs() as usize];
        if literal > 0 { v } else { -v }
    }

    /// Make a literal true: a guess, or forced by the clauses.
    fn assign(&mut self, literal: i64, decision: bool) {
        let v = literal.unsigned_abs() as usize;
        self.value[v] = if literal > 0 { 1 } else { -1 };
        self.trail.push(literal);
        self.assignment.set(0, v - 1, if literal > 0 { 1 } else { 0 });
        self.assignment.mark(0, v - 1, if decision { "pivot" } else { "path" });
        for &c in &self.occurs[v] {
            self.table.mark(c, v - 1, if self.literal_value(self.sign_in(c, v)) > 0 { "done" } else { "rejected" });
        }
    }

    /// The literal of variable v in clause c.
    fn sign_in(&self, c: usize, v: usize) -> i64 {
        for &literal in self.clause(c) {
            if literal.unsigned_abs() as usize == v {
                return literal;
            }
        }
        0
    }

    /// Take back every assignment made since the trail was `depth` long.
    fn undo(&mut self, depth: usize) {
        while self.trail.size() > depth {
            let v = self.trail.pop().unsigned_abs() as usize;
            self.value[v] = 0;
            self.assignment.clear(0, v - 1);
            self.assignment.mark(0, v - 1, "idle");
            for &c in &self.occurs[v] {
                self.table.mark(c, v - 1, "idle");
            }
        }
    }

    fn satisfied(&self, c: usize) -> bool {
        for &literal in self.clause(c) {
            if self.literal_value(literal) > 0 {
                return true;
            }
        }
        false
    }

    /// The literals of a clause whose variables are undecided.
    fn open_literals(&self, c: usize) -> Vec<i64> {
        let mut left = Vec::new();
        for &literal in self.clause(c) {
            if self.literal_value(literal) == 0 {
                left.push(literal);
            }
        }
        left
    }

    /// Make every forced assignment. Returns false if some clause can no longer be satisfied.
    fn propagate(&mut self) -> bool {
        loop {
            let mut forced = false;
            for c in 0..self.clause_count() {
                if self.satisfied(c) {
                    continue;
                }
                let left = self.open_literals(c);
                if left.is_empty() {
                    self.conflicts += 1;
                    self.t.set("conflicts", self.conflicts);
                    self.t.note(format!("Every literal of {} is false: a conflict", clause_text(self.clause(c))));
                    return false;
                }
                if left.len() == 1 {
                    // A unit clause: its last literal must be true.
                    self.table.mark(c, left[0].unsigned_abs() - 1, "active");
                    self.t.note(format!(
                        "Only {} is left in {}: it must be true",
                        literal_text(left[0]),
                        clause_text(self.clause(c))
                    ));
                    self.assign(left[0], false);
                    forced = true;
                    break;
                }
            }
            if forced {
                continue;
            }
            // A pure literal: a variable that occurs with only one sign in the clauses still open.
            for v in 1..=self.variables {
                if self.value[v] != 0 {
                    continue;
                }
                let mut signs = 0; // bit 1: occurs positive, bit 2: occurs negative
                for &c in &self.occurs[v] {
                    if !self.satisfied(c) {
                        signs |= if self.sign_in(c, v) > 0 { 1 } else { 2 };
                    }
                }
                if signs == 1 || signs == 2 {
                    let literal = if signs == 1 { v as i64 } else { -(v as i64) };
                    self.t.note(format!(
                        "x{} occurs only as {} in the open clauses: make it true",
                        v,
                        literal_text(literal)
                    ));
                    self.assign(literal, false);
                    forced = true;
                    break;
                }
            }
            if !forced {
                return true;
            }
        }
    }
}

fn tally(decisions: i64, conflicts: i64) -> String {
    let guesses = if decisions == 1 { "1 guess".to_string() } else { format!("{decisions} guesses") };
    let clashes = if conflicts == 1 { "1 conflict".to_string() } else { format!("{conflicts} conflicts") };
    format!("{guesses}, {clashes}")
}

/// A satisfying assignment (+1 true, -1 false, 0 either, for x1..xn), or nothing if there is none.
fn satisfiable(variables: usize, clauses: &[Clause], t: &Tracer) -> Vec<i64> {
    t.legend("pivot", "Guess");
    t.legend("path", "Forced");
    t.legend("done", "True");
    t.legend("rejected", "False");
    let mut dpll = Dpll::new(variables, clauses, t);
    if !dpll.solve() {
        t.note(format!("Unsatisfiable: every guess ends in a conflict ({})", tally(dpll.decisions, dpll.conflicts)));
        return Vec::new();
    }
    t.note(format!("Satisfiable: every clause has a true literal ({})", tally(dpll.decisions, dpll.conflicts)));
    dpll.value[1..].to_vec()
}

pub fn run(input: &Json, t: &Tracer) {
    let clauses: Vec<Clause> = input["clauses"].as_array().iter().map(|clause| clause.as_i64_vec()).collect();
    satisfiable(input["variables"].as_usize(), &clauses, t);
}
