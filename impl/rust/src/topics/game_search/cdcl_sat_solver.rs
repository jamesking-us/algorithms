//! Conflict-driven clause learning (CDCL): a SAT solver that guesses and propagates like DPLL, but after
//! each conflict works out which earlier assignments caused it, records that as a new clause, and jumps
//! straight back to the level where the new clause forces a value. With learning switched off it is plain
//! chronological backtracking, for comparison.

use algoviz::prelude::*;

type Clause = Vec<i64>;

fn literal_text(literal: i64) -> String {
    if literal > 0 { format!("x{literal}") } else { format!("¬x{}", -literal) }
}

fn clause_text(clause: &Clause) -> String {
    if clause.is_empty() {
        return "the empty clause".to_string();
    }
    let mut text = String::new();
    for (i, &literal) in clause.iter().enumerate() {
        if i > 0 {
            text += " ∨ ";
        }
        text += &literal_text(literal);
    }
    text
}

fn contains(clause: &Clause, literal: i64) -> bool {
    clause.contains(&literal)
}

/// The resolvent of two clauses on a variable that one has plainly and the other negated:
/// every other literal of both, each once, the first clause's literals first.
fn resolve(clause: &Clause, reason: &Clause, variable: i64) -> Clause {
    let mut result = Vec::new();
    for &literal in clause {
        if literal.abs() != variable {
            result.push(literal);
        }
    }
    for &literal in reason {
        if literal.abs() != variable && !contains(&result, literal) {
            result.push(literal);
        }
    }
    result
}

fn variable_names(variables: usize) -> Vec<String> {
    (1..=variables).map(|v| format!("x{v}")).collect()
}

fn var(literal: i64) -> usize {
    literal.unsigned_abs() as usize
}

/// A formula over variables x1..xn: every clause must have at least one true literal.
///
/// A literal is a variable number, negative for "not". The trail lists the literals made true, in order;
/// each has a decision level (how many guesses were in force when it was made) and, unless it was a
/// guess, a reason: the clause that forced it.
struct Solver<'a> {
    t: &'a Tracer,
    clauses: Vec<Clause>,
    names: Vec<String>, // c1, c2, ... for the formula's clauses and L1, L2, ... for learned ones
    table: TracedGrid,
    shown: TracedSymbolStack,
    value: Vec<i64>, // +1 true, -1 false, 0 not yet decided
    decisions: i64,
    conflicts: i64,
    level_of: Vec<usize>,
    reason: Vec<Option<usize>>, // the clause that forced the variable, None for a guess
    trail: Vec<i64>,
    level_start: Vec<usize>, // the length of the trail when each guess was made
    flipped: Vec<bool>,      // without learning: whether a level's guess has been tried both ways
    learned: i64,
}

impl<'a> Solver<'a> {
    fn new(variables: usize, clauses: &[Clause], t: &'a Tracer) -> Solver<'a> {
        let table = t.table("clauses", NO_LABELS, &variable_names(variables));
        let shown = t.symbol_stack("trail");
        let mut solver = Solver {
            t,
            clauses: Vec::new(),
            names: Vec::new(),
            table,
            shown,
            value: vec![0; variables + 1],
            decisions: 0,
            conflicts: 0,
            level_of: vec![0; variables + 1],
            reason: vec![None; variables + 1],
            trail: Vec::new(),
            level_start: Vec::new(),
            flipped: Vec::new(),
            learned: 0,
        };
        for clause in clauses {
            let name = format!("c{}", solver.clauses.len() + 1);
            solver.add_clause(clause, &name);
        }
        solver
    }

    /// Propagate, guess, and on every conflict either learn a clause and jump back, or backtrack.
    fn solve(&mut self, learning: bool) -> bool {
        self.t.set("level", 0);
        loop {
            let Some(conflict) = self.propagate() else {
                if !self.decide() {
                    return true;
                }
                continue;
            };
            self.conflicts += 1;
            self.t.set("conflicts", self.conflicts);
            let failed = self.clauses[conflict].clone();
            for &literal in &failed {
                self.table.mark(conflict, var(literal) - 1, "target");
            }
            self.t.note(format!("Conflict: every literal of {} is false", self.names[conflict]));
            let mut learned = Vec::new();
            if learning {
                learned = self.analyse(conflict);
            }
            for &literal in &failed {
                self.table.mark(conflict, var(literal) - 1, "visited");
            }
            if !learning {
                if !self.backtrack() {
                    return false;
                }
            } else if learned.is_empty() {
                return false;
            } else {
                self.learn(&learned);
            }
        }
    }

    fn clause_count(&self) -> usize {
        self.clauses.len()
    }

    /// Append a clause to the formula and to the table: +1 or -1 where a variable occurs.
    fn add_clause(&mut self, clause: &Clause, name: &str) -> usize {
        let row = self.table.add_labelled_row(&format!("{}: {}", name, clause_text(clause)));
        for &literal in clause {
            self.table.set(row, var(literal) - 1, if literal > 0 { 1 } else { -1 });
        }
        self.clauses.push(clause.clone());
        self.names.push(name.to_string());
        row
    }

    fn level(&self) -> usize {
        self.level_start.len()
    }

    fn level_of(&self, literal: i64) -> usize {
        self.level_of[var(literal)]
    }

    /// +1 if the literal is true, -1 if it is false, 0 if its variable is undecided.
    fn literal_value(&self, literal: i64) -> i64 {
        let v = self.value[var(literal)];
        if literal > 0 { v } else { -v }
    }

    /// Make a literal true at the current level: a guess (reason None), or forced by a clause.
    fn assign(&mut self, literal: i64, reason: Option<usize>) {
        let v = var(literal);
        self.value[v] = if literal > 0 { 1 } else { -1 };
        self.level_of[v] = self.level();
        self.reason[v] = reason;
        self.trail.push(literal);
        let why = match reason {
            None => "guess",
            Some(r) => self.names[r].as_str(),
        };
        let entry = format!("{} @{} {}", literal_text(literal), self.level(), why);
        self.shown.push(&entry);
        for c in 0..self.clause_count() {
            if contains(&self.clauses[c], literal) {
                self.table.mark(c, v - 1, "done");
            } else if contains(&self.clauses[c], -literal) {
                self.table.mark(c, v - 1, "visited");
            }
        }
    }

    /// Take back every assignment made since the trail was `length` long.
    fn undo_to(&mut self, length: usize) {
        while self.trail.len() > length {
            let literal = self.trail.pop().unwrap();
            let v = var(literal);
            self.shown.pop();
            self.value[v] = 0;
            for c in 0..self.clause_count() {
                if contains(&self.clauses[c], literal) || contains(&self.clauses[c], -literal) {
                    self.table.mark(c, v - 1, "idle");
                }
            }
        }
    }

    /// Drop every decision level above `level`.
    fn jump_back(&mut self, target: usize) {
        if target < self.level() {
            self.undo_to(self.level_start[target]);
            self.level_start.truncate(target);
            self.flipped.truncate(target);
        }
        self.t.set("level", self.level());
    }

    fn satisfied(&self, c: usize) -> bool {
        for &literal in &self.clauses[c] {
            if self.literal_value(literal) > 0 {
                return true;
            }
        }
        false
    }

    /// Make every forced assignment. Returns the number of a clause with every literal false, or None.
    fn propagate(&mut self) -> Option<usize> {
        let mut changed = true;
        while changed {
            changed = false;
            for c in 0..self.clause_count() {
                if self.satisfied(c) {
                    continue;
                }
                let mut left = Vec::new();
                for &literal in &self.clauses[c] {
                    if self.literal_value(literal) == 0 {
                        left.push(literal);
                    }
                }
                if left.is_empty() {
                    return Some(c);
                }
                if left.len() == 1 {
                    // A unit clause: its last literal must be true, and the clause is the reason.
                    self.assign(left[0], Some(c));
                    changed = true;
                }
            }
        }
        None
    }

    /// Guess true for the lowest-numbered undecided variable. False if every clause is already satisfied.
    fn decide(&mut self) -> bool {
        let mut open = false;
        for c in 0..self.clause_count() {
            if !self.satisfied(c) {
                open = true;
            }
        }
        if !open {
            return false;
        }
        let mut v = 1;
        while self.value[v] != 0 {
            v += 1;
        }
        self.level_start.push(self.trail.len());
        self.flipped.push(false);
        self.decisions += 1;
        self.t.set("decisions", self.decisions);
        self.t.set("level", self.level());
        self.assign(v as i64, None);
        true
    }

    fn at_current_level(&self, literals: &Clause) -> usize {
        let mut count = 0;
        for &literal in literals {
            if self.level_of(literal) == self.level() {
                count += 1;
            }
        }
        count
    }

    /// Work back from a conflict to a clause that the formula implies and that rules it out.
    ///
    /// Start from the clause with every literal false. While it has more than one literal from the
    /// current level, resolve it with the reason of the one assigned last. What is left has a single
    /// literal from the current level: the first unique implication point. At level 0 nothing was
    /// guessed, so the resolving goes on until no literal is left at all.
    fn analyse(&mut self, conflict: usize) -> Clause {
        let mut result = self.clauses[conflict].clone();
        self.t.set("resolvent", clause_text(&result));
        let mut position = self.trail.len() - 1;
        let keep = if self.level() > 0 { 1 } else { 0 };
        while self.at_current_level(&result) > keep {
            while !contains(&result, -self.trail[position]) {
                position -= 1;
            }
            let v = var(self.trail[position]);
            let because = self.reason[v].unwrap();
            self.table.mark(because, v - 1, "active");
            result = resolve(&result, &self.clauses[because], v as i64);
            self.t.note(format!(
                "{} was forced by {}: resolving on x{} leaves {}",
                literal_text(self.trail[position]),
                self.names[because],
                v,
                clause_text(&result)
            ));
            self.t.set("resolvent", clause_text(&result));
            self.table.mark(because, v - 1, "done");
        }
        result
    }

    /// Add a learned clause, jump back to the deepest level of its other literals, and make its
    /// one literal from the conflict level true: the clause now forces it.
    fn learn(&mut self, learned: &Clause) {
        let mut asserting = 0;
        let mut back = 0;
        for &literal in learned {
            if self.level_of(literal) == self.level() {
                asserting = literal;
            } else if self.level_of(literal) > back {
                back = self.level_of(literal);
            }
        }
        self.learned += 1;
        self.t.note(format!(
            "Learn L{}: {}. Jump back to level {}, where it forces {}",
            self.learned,
            clause_text(learned),
            back,
            literal_text(asserting)
        ));
        self.jump_back(back);
        let row = self.add_clause(learned, &format!("L{}", self.learned));
        for &literal in learned {
            if literal != asserting {
                self.table.mark(row, var(literal) - 1, "visited");
            }
        }
        self.t.set("resolvent", Json::Null);
        self.assign(asserting, Some(row));
    }

    /// Without learning: return to the most recent guess not yet tried both ways and flip it.
    /// False if there is none left.
    fn backtrack(&mut self) -> bool {
        while self.level() > 0 && *self.flipped.last().unwrap() {
            self.jump_back(self.level() - 1);
        }
        if self.level() == 0 {
            return false;
        }
        let start = *self.level_start.last().unwrap();
        let guess = self.trail[start];
        self.t.note(format!("Take back the latest guess not yet tried both ways, x{}, and try it false", guess.abs()));
        self.undo_to(start);
        *self.flipped.last_mut().unwrap() = true;
        self.t.set("level", self.level());
        self.assign(-guess, None);
        true
    }
}

fn tally(solver: &Solver) -> String {
    let guesses = if solver.decisions == 1 { "1 guess".to_string() } else { format!("{} guesses", solver.decisions) };
    let clashes =
        if solver.conflicts == 1 { "1 conflict".to_string() } else { format!("{} conflicts", solver.conflicts) };
    format!("{guesses}, {clashes}")
}

/// A satisfying assignment (+1 true, -1 false, 0 either, for x1..xn), or nothing if there is none.
fn satisfiable(variables: usize, clauses: &[Clause], learning: bool, t: &Tracer) -> Vec<i64> {
    t.legend("done", "True");
    t.legend("visited", "False");
    t.legend("target", "Conflict");
    t.legend("active", "Resolved on");
    let mut solver = Solver::new(variables, clauses, t);
    if solver.solve(learning) {
        t.note(format!("Satisfiable: every clause has a true literal ({})", tally(&solver)));
        return solver.value[1..].to_vec();
    }
    if learning {
        t.note(format!(
            "Resolving reached the empty clause, which nothing satisfies: unsatisfiable ({})",
            tally(&solver)
        ));
    } else {
        t.note(format!("Unsatisfiable: every guess has failed both ways ({})", tally(&solver)));
    }
    Vec::new()
}

pub fn run(input: &Json, t: &Tracer) {
    let clauses: Vec<Clause> = input["clauses"].as_array().iter().map(|clause| clause.as_i64_vec()).collect();
    satisfiable(input["variables"].as_usize(), &clauses, input["learning"].as_bool(), t);
}
