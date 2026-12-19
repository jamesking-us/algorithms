//! Symbolic execution: run a function on unknown inputs, fork at every branch that depends on them,
//! carry the condition each path needs, drop paths whose condition nothing satisfies, and solve the
//! condition of a path that reaches a failure to get an input that triggers it.

use std::rc::Rc;

use algoviz::prelude::*;

fn negated(comparison: &str) -> &'static str {
    match comparison {
        "<" => ">=",
        ">=" => "<",
        ">" => "<=",
        "<=" => ">",
        "==" => "!=",
        "!=" => "==",
        _ => panic!("unknown comparison {comparison}"),
    }
}

fn holds(left: i64, comparison: &str, right: i64) -> bool {
    match comparison {
        "<" => left < right,
        "<=" => left <= right,
        ">" => left > right,
        ">=" => left >= right,
        "==" => left == right,
        "!=" => left != right,
        _ => panic!("unknown comparison {comparison}"),
    }
}

fn spaced(tokens: &Json) -> String {
    let mut text = String::new();
    for token in tokens.as_array() {
        if !text.is_empty() {
            text += " ";
        }
        text += token.as_str();
    }
    text
}

/// One statement of the function, and the row of the table of code it is shown in.
///
/// `kind` is "def" (target = expr), "if" (condition, then, otherwise), "while" (condition, then) or
/// "fail". An expression is one operand or `operand op operand` with op one of + - *; a condition is
/// `operand comparison operand`.
struct Statement {
    kind: &'static str,
    row: usize,
    target: String,
    tokens: Vec<String>,
    then: Rc<Vec<Statement>>,
    otherwise: Rc<Vec<Statement>>,
}

/// Turn the statements of the input into Statement objects, adding a line of code for each. A line
/// starts with one dot for each block it is nested in.
fn parse(source: &Json, depth: usize, labels: &mut Vec<String>) -> Rc<Vec<Statement>> {
    let indent = "· ".repeat(depth);
    let mut out = Vec::new();
    for item in source.as_array() {
        let mut statement = Statement {
            kind: "fail",
            row: labels.len(),
            target: String::new(),
            tokens: Vec::new(),
            then: Rc::new(Vec::new()),
            otherwise: Rc::new(Vec::new()),
        };
        if item.contains("def") {
            statement.kind = "def";
            statement.target = item["def"].as_str().to_string();
            statement.tokens = item["expr"].as_string_vec();
            labels.push(format!("{indent}{} = {}", statement.target, spaced(&item["expr"])));
        } else if item.contains("if") {
            statement.kind = "if";
            statement.tokens = item["if"].as_string_vec();
            labels.push(format!("{indent}if {}:", spaced(&item["if"])));
            statement.then = parse(&item["then"], depth + 1, labels);
            if item.contains("else") && !item["else"].is_empty() {
                labels.push(format!("{indent}else:"));
                statement.otherwise = parse(&item["else"], depth + 1, labels);
            }
        } else if item.contains("while") {
            statement.kind = "while";
            statement.tokens = item["while"].as_string_vec();
            labels.push(format!("{indent}while {}:", spaced(&item["while"])));
            statement.then = parse(&item["do"], depth + 1, labels);
        } else {
            labels.push(format!("{indent}fail()"));
        }
        out.push(statement);
    }
    Rc::new(out)
}

/// A symbolic value: the coefficient of each input, then a constant. With inputs x and y, {2, -1, 3}
/// is 2*x - y + 3 and {0, 0, 7} is the number 7.
type Linear = Vec<i64>;

/// `left comparison right`, where each side is a linear expression over the inputs.
struct Constraint {
    left: Linear,
    comparison: String,
    right: Linear,
}

/// What the solver found: the first point that satisfies the constraints, if any, and how many do.
struct Solution {
    found: bool,
    point: Vec<i64>,
    count: i64,
}

/// The statements still to do on a path: a stack of (statements, index of the next one).
type Work = Vec<(Rc<Vec<Statement>>, usize)>;

fn is_constant(value: &Linear) -> bool {
    value[..value.len() - 1].iter().all(|&c| c == 0)
}

/// The function, its inputs, and what the exploration has found so far.
struct Explorer {
    t: Tracer,
    inputs: Vec<String>,
    lo: i64,
    hi: i64,
    unroll: i64,
    body: Rc<Vec<Statement>>,
    executed: Vec<i64>,
    code: TracedGrid,
    tree: TracedNodes,
    condition: TracedSymbolStack,
    constraints: Vec<Constraint>,
    names: Vec<String>, // the variables assigned so far on this path, and their values
    values: Vec<Linear>,
    paths: i64,
    solver_calls: i64,
    failures: Vec<Vec<i64>>,     // an input for each path that reaches fail()
    outcomes: Vec<&'static str>, // how each path ended
}

impl Explorer {
    fn new(input: &Json, t: &Tracer) -> Explorer {
        let inputs = input["inputs"].as_string_vec();
        if inputs.is_empty() || inputs.len() > 2 {
            panic!("one or two inputs");
        }
        let header = inputs.join(", ");
        let mut labels = vec![format!("f({header}):")];
        let body = parse(&input["body"], 0, &mut labels);
        let executed = vec![0; labels.len()];
        let code = t.table("code", &labels, &["runs"]);
        let tree = t.nodes("paths", "tree");
        let condition = t.symbol_stack("path condition");
        Explorer {
            t: t.clone(),
            inputs,
            lo: input["domain"][0].as_i64(),
            hi: input["domain"][1].as_i64(),
            unroll: input["unroll"].as_i64(),
            body,
            executed,
            code,
            tree,
            condition,
            constraints: Vec::new(),
            names: Vec::new(),
            values: Vec::new(),
            paths: 0,
            solver_calls: 0,
            failures: Vec::new(),
            outcomes: Vec::new(),
        }
    }

    fn run(&mut self) {
        let root = self.tree.create_labelled(0, "start");
        let work: Work = vec![(self.body.clone(), 0)];
        self.explore(work, root, 0);
    }

    fn cut(&self) -> usize {
        self.outcomes.iter().filter(|&&o| o == "cut").count()
    }

    // -- symbolic values -----------------------------------------------------------

    fn constant(&self, value: i64) -> Linear {
        let mut out = vec![0; self.inputs.len()];
        out.push(value);
        out
    }

    fn operand(&self, token: &str) -> Linear {
        if let Some(input) = self.inputs.iter().position(|i| i == token) {
            let mut value = self.constant(0);
            value[input] = 1;
            return value;
        }
        if let Some(name) = self.names.iter().position(|n| n == token) {
            return self.values[name].clone();
        }
        if token.as_bytes()[0].is_ascii_lowercase() {
            panic!("{token} is read before it is written");
        }
        self.constant(token.parse().unwrap())
    }

    /// The symbolic value of `operand` or `operand op operand`.
    fn evaluate(&self, tokens: &[String]) -> Linear {
        let mut left = self.operand(&tokens[0]);
        if tokens.len() == 1 {
            return left;
        }
        let right = self.operand(&tokens[2]);
        if tokens[1] == "+" || tokens[1] == "-" {
            let sign = if tokens[1] == "+" { 1 } else { -1 };
            for k in 0..left.len() {
                left[k] += sign * right[k];
            }
            return left;
        }
        if tokens[1] == "*" {
            if !is_constant(&left) && !is_constant(&right) {
                panic!("a product of two unknowns is not linear");
            }
            let factor = if is_constant(&left) { left[left.len() - 1] } else { right[right.len() - 1] };
            let mut scaled = if is_constant(&left) { right } else { left };
            for c in scaled.iter_mut() {
                *c *= factor;
            }
            return scaled;
        }
        panic!("unknown operator {}", tokens[1]);
    }

    /// A linear expression as text, such as `x + 3` or `2*x - y`.
    fn text(&self, value: &Linear) -> String {
        let mut out = String::new();
        for k in 0..self.inputs.len() {
            let c = value[k];
            if c == 0 {
                continue;
            }
            let term = if c.abs() == 1 { self.inputs[k].clone() } else { format!("{}*{}", c.abs(), self.inputs[k]) };
            if out.is_empty() {
                out = if c > 0 { term } else { format!("-{term}") };
            } else {
                out += &format!("{}{term}", if c > 0 { " + " } else { " - " });
            }
        }
        let c = value[value.len() - 1];
        if out.is_empty() {
            return c.to_string();
        }
        if c > 0 {
            out += &format!(" + {c}");
        } else if c < 0 {
            out += &format!(" - {}", -c);
        }
        out
    }

    fn describe(&self, constraint: &Constraint) -> String {
        format!("{} {} {}", self.text(&constraint.left), constraint.comparison, self.text(&constraint.right))
    }

    // -- the solver ----------------------------------------------------------------

    fn satisfied(&self, point: &[i64]) -> bool {
        for constraint in &self.constraints {
            let mut left = constraint.left[constraint.left.len() - 1];
            let mut right = constraint.right[constraint.right.len() - 1];
            for k in 0..point.len() {
                left += constraint.left[k] * point[k];
                right += constraint.right[k] * point[k];
            }
            if !holds(left, &constraint.comparison, right) {
                return false;
            }
        }
        true
    }

    /// Try every combination of input values in the domain, smallest first. Returns the first one that
    /// satisfies the whole path condition (if any) and, if `count_all`, how many do.
    fn solve(&mut self, count_all: bool) -> Solution {
        self.solver_calls += 1;
        let mut solution = Solution { found: false, point: Vec::new(), count: 0 };
        let mut point = vec![self.lo; self.inputs.len()];
        loop {
            if self.satisfied(&point) {
                solution.count += 1;
                if !solution.found {
                    solution.found = true;
                    solution.point = point.clone();
                }
                if !count_all {
                    break;
                }
            }
            let mut k = point.len() as i64 - 1;
            while k >= 0 && point[k as usize] == self.hi {
                point[k as usize] = self.lo;
                k -= 1;
            }
            if k < 0 {
                break;
            }
            point[k as usize] += 1;
        }
        solution
    }

    // -- exploration ---------------------------------------------------------------

    /// A path has ended at this node of the tree.
    fn finish(&mut self, node: Node, outcome: &'static str, state: &str) {
        self.paths += 1;
        self.t.set("paths", self.paths);
        self.outcomes.push(outcome);
        self.tree.note(node, outcome);
        self.tree.mark(node, state);
    }

    /// Add a constraint to the path condition and a child to the tree. If nothing in the domain
    /// satisfies the condition any more, the path is dropped and None is returned.
    fn branch(&mut self, node: Node, field: &str, label: &str, constraint: Constraint) -> Option<Node> {
        let child = self.tree.create_labelled(0, label);
        self.tree.set_child(node, field, child);
        let described = self.describe(&constraint);
        self.constraints.push(constraint);
        self.condition.push(&described);
        let solution = self.solve(false);
        self.t.set("solver calls", self.solver_calls);
        if !solution.found {
            self.tree.note(child, "unsat");
            self.tree.mark(child, "rejected");
            self.leave();
            return None;
        }
        Some(child)
    }

    /// Back out of the branch taken last.
    fn leave(&mut self) {
        self.constraints.pop();
        self.condition.pop();
    }

    /// Run the statements still to do on this path. `unrolled` counts the loop iterations taken so far
    /// on this path.
    fn explore(&mut self, mut work: Work, node: Node, mut unrolled: i64) {
        while !work.is_empty() {
            let top = work.len() - 1;
            let statements = work[top].0.clone();
            let k = work[top].1;
            if k == statements.len() {
                work.pop();
                continue;
            }
            work[top].1 = k + 1;
            let statement = &statements[k];
            self.executed[statement.row] += 1;
            self.code.set(statement.row, 0, self.executed[statement.row]);
            if statement.kind == "def" {
                let value = self.evaluate(&statement.tokens);
                let shown = self.text(&value);
                if let Some(known) = self.names.iter().position(|n| *n == statement.target) {
                    self.values[known] = value;
                } else {
                    self.names.push(statement.target.clone());
                    self.values.push(value);
                }
                self.t.set(&statement.target, shown);
                continue;
            }
            if statement.kind == "fail" {
                let solution = self.solve(true);
                self.t.set("solver calls", self.solver_calls);
                self.failures.push(solution.point.clone());
                self.finish(node, "BUG", "target");
                let mut total = 1;
                let mut found = String::new();
                for i in 0..self.inputs.len() {
                    total *= self.hi - self.lo + 1;
                    if !found.is_empty() {
                        found += ", ";
                    }
                    found += &format!("{} = {}", self.inputs[i], solution.point[i]);
                }
                self.t.note(format!(
                    "fail() is reached. Solving the path condition gives {found}; {} of the {total} possible inputs \
                     take this path",
                    solution.count
                ));
                return;
            }
            let left = self.evaluate(&statement.tokens[0..1]);
            let right = self.evaluate(&statement.tokens[2..3]);
            let comparison = statement.tokens[1].as_str();
            let looping = statement.kind == "while";
            if is_constant(&left) && is_constant(&right) {
                // Nothing unknown in the condition: only one way to go, and no fork.
                if holds(left[left.len() - 1], comparison, right[right.len() - 1]) {
                    if looping {
                        if unrolled == self.unroll {
                            self.finish(node, "cut", "frontier");
                            return;
                        }
                        unrolled += 1;
                        work[top].1 = k; // after the body, test the condition again
                    }
                    work.push((statement.then.clone(), 0));
                } else if !looping {
                    work.push((statement.otherwise.clone(), 0));
                }
                continue;
            }
            let names = self.names.clone();
            let values = self.values.clone();
            let mut below: Work = work[..top].to_vec();
            let child = self.branch(
                node,
                "0",
                &format!("{}{comparison}{}", statement.tokens[0], statement.tokens[2]),
                Constraint { left: left.clone(), comparison: comparison.to_string(), right: right.clone() },
            );
            if let Some(child) = child {
                if looping && unrolled == self.unroll {
                    self.finish(child, "cut", "frontier");
                } else {
                    let mut taken = below.clone();
                    taken.push((statements.clone(), if looping { k } else { k + 1 }));
                    taken.push((statement.then.clone(), 0));
                    self.explore(taken, child, if looping { unrolled + 1 } else { unrolled });
                }
                self.leave();
            }
            for i in 0..self.names.len() {
                // the other branch starts from the values at the fork
                if i >= names.len() {
                    self.t.set(&self.names[i], Json::Null);
                } else if self.values[i] != values[i] {
                    self.t.set(&names[i], self.text(&values[i]));
                }
            }
            self.names = names;
            self.values = values;
            let child = self.branch(
                node,
                "1",
                &format!("{}{}{}", statement.tokens[0], negated(comparison), statement.tokens[2]),
                Constraint { left, comparison: negated(comparison).to_string(), right },
            );
            if let Some(child) = child {
                below.push((statements.clone(), k + 1));
                below.push((statement.otherwise.clone(), 0));
                self.explore(below, child, unrolled);
                self.leave();
            }
            return;
        }
        self.finish(node, "ok", "done");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Ends normally");
    t.legend("target", "Reaches fail()");
    t.legend("rejected", "No input takes this path");
    t.legend("frontier", "Cut off: loop limit reached");
    let mut explorer = Explorer::new(input, t);
    explorer.run();
    let mut summary = format!(
        "{} paths explored with {} solver calls; {} reach fail()",
        explorer.paths,
        explorer.solver_calls,
        explorer.failures.len()
    );
    if explorer.cut() > 0 {
        summary += &format!(
            "; {} cut off after {} loop iterations, so longer runs were not examined",
            explorer.cut(),
            explorer.unroll
        );
    }
    t.note(summary);
}
