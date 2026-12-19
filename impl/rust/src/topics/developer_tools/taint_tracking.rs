//! Taint tracking: mark what untrusted sources return, carry the mark through assignments, joins and
//! calls without running the program, and report every path by which it reaches a call that acts. One
//! real run of the program then shows which of the reported flows actually happen.

use algoviz::prelude::*;

/// A variable (its column in the table), a number, or a piece of text.
#[derive(Clone, Copy)]
struct Operand {
    variable: Option<usize>, // None for a literal
    number: Option<i64>,     // None for a variable or for text
}

/// One statement and its row in the table of code.
///
/// `kind` is "def" (target = operand, or target = operand + operand), "call" (a call, with or without
/// a target) or "if" (`operand comparison operand`, then, otherwise).
#[derive(Default)]
struct Statement {
    kind: &'static str,
    row: usize,
    target: Option<usize>,
    callee: String,
    operands: Vec<Operand>,
    comparison: String,
    then: Vec<Statement>,
    otherwise: Vec<Statement>,
}

/// A helper function: parameters, body and the variable it returns.
#[derive(Default)]
struct Function {
    name: String,
    params: Vec<usize>,
    locals: Vec<usize>,
    body: Vec<Statement>,
    result: usize,
    header_row: usize,
    return_row: usize,
}

fn contains(names: &[String], name: &str) -> bool {
    names.iter().any(|n| n == name)
}

/// A main body and helper functions, turned into statements, lines of code and variables.
struct Program {
    sources: Vec<String>,
    sanitisers: Vec<String>,
    sinks: Vec<String>,
    labels: Vec<String>,     // the lines of code
    variables: Vec<String>,  // the columns: every variable of the main body, then of each function
    scope: Vec<i64>,         // which function each variable belongs to, -1 for the main body
    source_rows: Vec<usize>, // the lines that call a source; taint label k comes from source_rows[k]
    functions: Vec<Function>,
    body: Vec<Statement>,
}

impl Program {
    fn new(input: &Json) -> Program {
        let mut program = Program {
            sources: input["sources"].as_string_vec(),
            sanitisers: input["sanitisers"].as_string_vec(),
            sinks: input["sinks"].as_string_vec(),
            labels: Vec::new(),
            variables: Vec::new(),
            scope: Vec::new(),
            source_rows: Vec::new(),
            functions: Vec::new(),
            body: Vec::new(),
        };
        let helpers = input.contains("functions");
        if helpers {
            for spec in input["functions"].as_array() {
                program.functions.push(Function { name: spec["name"].as_str().to_string(), ..Default::default() });
            }
        }
        program.body = program.parse(&input["body"], -1, 0);
        for k in 0..program.functions.len() {
            let spec = &input["functions"][k];
            let header_row = program.labels.len();
            program.labels.push(format!(
                "def {}({}):",
                program.functions[k].name,
                spec["params"].as_string_vec().join(", ")
            ));
            let mut params = Vec::new();
            for name in spec["params"].as_array() {
                params.push(program.variable(name.as_str(), k as i64));
            }
            let body = program.parse(&spec["body"], k as i64, 1);
            let result = program.variable(spec["result"].as_str(), k as i64);
            let return_row = program.labels.len();
            program.labels.push(format!("  return {}", spec["result"].as_str()));
            let mut locals = Vec::new();
            for v in 0..program.variables.len() {
                if program.scope[v] == k as i64 {
                    locals.push(v);
                }
            }
            let function = &mut program.functions[k];
            function.header_row = header_row;
            function.params = params;
            function.body = body;
            function.result = result;
            function.return_row = return_row;
            function.locals = locals;
        }
        for row in 0..program.labels.len() {
            program.labels[row] = format!("{}: {}", row + 1, program.labels[row]);
        }
        program
    }

    fn function(&self, name: &str) -> Option<&Function> {
        self.functions.iter().find(|f| f.name == name)
    }

    /// The number of the taint label that the source called on a line gives out.
    fn label_of(&self, row: usize) -> usize {
        self.source_rows.iter().position(|&r| r == row).unwrap_or(self.source_rows.len())
    }

    /// The column of a variable, adding one the first time the name is met in its scope.
    fn variable(&mut self, name: &str, in_scope: i64) -> usize {
        for v in 0..self.variables.len() {
            if self.variables[v] == name && self.scope[v] == in_scope {
                return v;
            }
        }
        self.variables.push(name.to_string());
        self.scope.push(in_scope);
        self.variables.len() - 1
    }

    fn operand(&mut self, token: &str, in_scope: i64) -> Operand {
        let first = token.as_bytes()[0];
        if first.is_ascii_lowercase() {
            return Operand { variable: Some(self.variable(token, in_scope)), number: None };
        }
        if first == b'-' || first.is_ascii_digit() {
            return Operand { variable: None, number: Some(token.parse().unwrap()) };
        }
        Operand { variable: None, number: None }
    }

    fn parse(&mut self, source: &Json, in_scope: i64, depth: usize) -> Vec<Statement> {
        let indent = " ".repeat(2 * depth);
        let mut out = Vec::new();
        for item in source.as_array() {
            let mut statement = Statement { row: self.labels.len(), ..Default::default() };
            if item.contains("if") {
                statement.kind = "if";
                let condition = item["if"].as_string_vec();
                statement.operands.push(self.operand(&condition[0], in_scope));
                statement.operands.push(self.operand(&condition[2], in_scope));
                statement.comparison = condition[1].clone();
                self.labels.push(format!("{indent}if {}:", condition.join(" ")));
                statement.then = self.parse(&item["then"], in_scope, depth + 1);
                if item.contains("else") && !item["else"].is_empty() {
                    self.labels.push(format!("{indent}else:"));
                    statement.otherwise = self.parse(&item["else"], in_scope, depth + 1);
                }
            } else if item.contains("call") {
                statement.kind = "call";
                statement.callee = item["call"].as_str().to_string();
                let arguments = item["args"].as_string_vec();
                for token in &arguments {
                    let operand = self.operand(token, in_scope);
                    statement.operands.push(operand);
                }
                let mut text = format!("{}({})", statement.callee, arguments.join(", "));
                if item.contains("def") {
                    text = format!("{} = {text}", item["def"].as_str());
                }
                if contains(&self.sources, &statement.callee) {
                    self.source_rows.push(statement.row);
                }
                self.labels.push(format!("{indent}{text}"));
                if item.contains("def") {
                    statement.target = Some(self.variable(item["def"].as_str(), in_scope));
                }
            } else {
                statement.kind = "def";
                let tokens = item["expr"].as_string_vec();
                for k in (0..tokens.len()).step_by(2) {
                    let operand = self.operand(&tokens[k], in_scope);
                    statement.operands.push(operand);
                }
                self.labels.push(format!("{indent}{} = {}", item["def"].as_str(), tokens.join(" ")));
                statement.target = Some(self.variable(item["def"].as_str(), in_scope));
            }
            out.push(statement);
        }
        out
    }
}

/// Follow taint through the program text. Both arms of every `if` are followed, and what either
/// leaves tainted stays tainted after it.
///
/// state[v][k] says how taint label k reached variable v: the number of the last step of its route, or
/// None if it has not. A step is a cell of the table, and the step before it.
struct StaticAnalysis<'a> {
    program: &'a Program,
    table: &'a mut TracedGrid,
    flows: &'a mut TracedGrid,
    t: &'a Tracer,
    count: usize,
    step_row: Vec<usize>,
    step_column: Vec<usize>,
    step_before: Vec<Option<usize>>,
    state: Vec<Vec<Option<usize>>>,
    calling: Vec<String>,
    found: Vec<(usize, usize)>, // the flows reported: (label, row of the sink)
}

impl<'a> StaticAnalysis<'a> {
    fn new(program: &'a Program, table: &'a mut TracedGrid, flows: &'a mut TracedGrid, t: &'a Tracer) -> Self {
        let count = program.source_rows.len();
        StaticAnalysis {
            program,
            table,
            flows,
            t,
            count,
            step_row: Vec::new(),
            step_column: Vec::new(),
            step_before: Vec::new(),
            state: vec![vec![None; count]; program.variables.len()],
            calling: Vec::new(),
            found: Vec::new(),
        }
    }

    fn block(&mut self, statements: &'a [Statement]) {
        for statement in statements {
            if statement.kind == "def" {
                self.assign(statement.row, statement.target.unwrap(), &statement.operands);
            } else if statement.kind == "call" {
                self.call(statement);
            } else {
                let before = self.state.clone();
                self.block(&statement.then);
                let after_then = self.state.clone();
                self.state = before;
                self.block(&statement.otherwise);
                for v in 0..self.state.len() {
                    // tainted after the `if` when tainted at the end of either arm
                    for k in 0..self.count {
                        if after_then[v][k].is_some() {
                            self.state[v][k] = after_then[v][k];
                        }
                    }
                }
            }
        }
    }

    fn step(&mut self, row: usize, column: usize, before: Option<usize>) -> usize {
        self.step_row.push(row);
        self.step_column.push(column);
        self.step_before.push(before);
        self.step_row.len() - 1
    }

    /// Write which sources taint variable v into its cell on a line.
    fn show(&mut self, row: usize, v: usize) {
        let mut numbers = String::new();
        for k in 0..self.count {
            if self.state[v][k].is_some() {
                if !numbers.is_empty() {
                    numbers += ",";
                }
                numbers += &(k + 1).to_string();
            }
        }
        if !numbers.is_empty() {
            self.table.set_text(row, v, &format!("S{numbers}"));
            self.table.mark(row, v, "target");
        } else {
            self.table.set_text(row, v, "ok");
            self.table.mark(row, v, "done");
        }
    }

    /// The target carries every label that some operand carries.
    fn assign(&mut self, row: usize, target: usize, operands: &[Operand]) {
        let mut merged: Vec<Option<usize>> = vec![None; self.count];
        for operand in operands {
            if let Some(variable) = operand.variable {
                for k in 0..self.count {
                    if merged[k].is_none() && self.state[variable][k].is_some() {
                        merged[k] = Some(self.step(row, target, self.state[variable][k]));
                    }
                }
            }
        }
        self.state[target] = merged;
        self.show(row, target);
    }

    /// A sink is called: each label on an argument is a flow from its source to here.
    fn report(&mut self, statement: &Statement) {
        for operand in &statement.operands {
            let Some(variable) = operand.variable else {
                continue;
            };
            self.show(statement.row, variable);
            for k in 0..self.count {
                let mut last = self.state[variable][k];
                let flow = (k, statement.row);
                if last.is_none() || self.found.contains(&flow) {
                    continue;
                }
                self.found.push(flow);
                let mut rows = Vec::new();
                while let Some(s) = last {
                    self.table.mark(self.step_row[s], self.step_column[s], "path");
                    rows.push(self.step_row[s]);
                    last = self.step_before[s];
                }
                rows.reverse();
                let mut route = String::new();
                for row in &rows {
                    route += &format!("{} > ", row + 1);
                }
                route += &(statement.row + 1).to_string();
                let row = self.flows.add_labelled_row(&format!("S{} to {}(): lines {route}", k + 1, statement.callee));
                self.flows.set(row, 0, rows.len());
                self.t.note(format!(
                    "Flow: what the source on line {} returned can reach {}() on line {}",
                    self.program.source_rows[k] + 1,
                    statement.callee,
                    statement.row + 1
                ));
            }
        }
    }

    fn call(&mut self, statement: &'a Statement) {
        let row = statement.row;
        let program = self.program;
        if contains(&program.sources, &statement.callee) {
            if let Some(target) = statement.target {
                let k = program.label_of(row);
                self.state[target] = vec![None; self.count];
                self.state[target][k] = Some(self.step(row, target, None));
                self.show(row, target);
            }
            return;
        }
        if contains(&program.sinks, &statement.callee) {
            self.report(statement);
        }
        if let Some(function) = program.function(&statement.callee) {
            if contains(&self.calling, &function.name) {
                panic!("recursion is not supported");
            }
            self.calling.push(function.name.clone());
            let mut arriving = Vec::new();
            for operand in &statement.operands {
                // read every argument before any parameter is written
                arriving.push(match operand.variable {
                    None => vec![None; self.count],
                    Some(v) => self.state[v].clone(),
                });
            }
            for &v in &function.locals {
                self.state[v] = vec![None; self.count];
            }
            for p in 0..function.params.len() {
                let parameter = function.params[p];
                for k in 0..self.count {
                    let before = arriving[p][k];
                    self.state[parameter][k] = before.map(|b| self.step(function.header_row, parameter, Some(b)));
                }
                self.show(function.header_row, parameter);
            }
            self.block(&function.body);
            self.show(function.return_row, function.result);
            self.calling.pop();
            if let Some(target) = statement.target {
                self.assign(row, target, &[Operand { variable: Some(function.result), number: None }]);
            }
            return;
        }
        let Some(target) = statement.target else {
            return;
        };
        if contains(&program.sanitisers, &statement.callee) || contains(&program.sinks, &statement.callee) {
            self.state[target] = vec![None; self.count]; // whatever went in, the result is clean
            self.show(row, target);
        } else {
            self.assign(row, target, &statement.operands); // an unknown function: assume the worst
        }
    }
}

/// Execute the program once, with a set of taint labels beside every value.
///
/// A value is a number, or nothing for text, whose content is not modelled.
struct Run<'a> {
    program: &'a Program,
    table: &'a mut TracedGrid,
    ran: usize, // the column that shows which lines ran
    value: Vec<Option<i64>>,
    taint: Vec<i64>, // bit k is set when label k is on the value
    depth: i64,
    happened: Vec<(usize, usize)>, // (label, row of the sink) for every tainted sink call
}

impl<'a> Run<'a> {
    fn new(program: &'a Program, table: &'a mut TracedGrid) -> Self {
        let n = program.variables.len();
        Run { program, table, ran: n, value: vec![None; n], taint: vec![0; n], depth: 0, happened: Vec::new() }
    }

    fn block(&mut self, statements: &'a [Statement]) {
        for statement in statements {
            self.table.set_text(statement.row, self.ran, "✓");
            if statement.kind == "if" {
                if self.compare(statement) {
                    self.block(&statement.then);
                } else {
                    self.block(&statement.otherwise);
                }
                continue;
            }
            let mut value: Option<i64> = None;
            let mut taint = 0;
            for k in 0..statement.operands.len() {
                let operand = statement.operands[k];
                let number = self.read(operand);
                taint |= match operand.variable {
                    None => 0,
                    Some(v) => self.taint[v],
                };
                if statement.kind == "def" {
                    // a sum of numbers is a number; anything else is text
                    if k == 0 {
                        value = number;
                    } else if let (Some(a), Some(b)) = (value, number) {
                        value = Some(a + b);
                    } else {
                        value = None;
                    }
                }
            }
            if statement.kind == "call" {
                let program = self.program;
                let function = program.function(&statement.callee);
                if contains(&program.sources, &statement.callee) {
                    taint = 1 << program.label_of(statement.row);
                } else if contains(&program.sinks, &statement.callee) {
                    for k in 0..program.source_rows.len() {
                        let flow = (k, statement.row);
                        if (taint >> k & 1) != 0 && !self.happened.contains(&flow) {
                            self.happened.push(flow);
                        }
                    }
                    taint = 0;
                } else if contains(&program.sanitisers, &statement.callee) {
                    taint = 0;
                } else if let Some(function) = function {
                    self.depth += 1;
                    if self.depth > 20 {
                        panic!("recursion is not supported");
                    }
                    let mut values = Vec::new();
                    let mut taints = Vec::new();
                    for &operand in &statement.operands {
                        values.push(self.read(operand));
                        taints.push(match operand.variable {
                            None => 0,
                            Some(v) => self.taint[v],
                        });
                    }
                    for p in 0..function.params.len() {
                        self.value[function.params[p]] = values[p];
                        self.taint[function.params[p]] = taints[p];
                    }
                    self.table.set_text(function.header_row, self.ran, "✓");
                    self.block(&function.body);
                    self.table.set_text(function.return_row, self.ran, "✓");
                    value = self.value[function.result];
                    taint = self.taint[function.result];
                    self.depth -= 1;
                }
            }
            if let Some(target) = statement.target {
                self.value[target] = value;
                self.taint[target] = taint;
            }
        }
    }

    /// The value of an operand: a number, or nothing for text.
    fn read(&self, operand: Operand) -> Option<i64> {
        match operand.variable {
            None => operand.number,
            Some(v) => self.value[v],
        }
    }

    fn compare(&self, statement: &Statement) -> bool {
        let left = self.read(statement.operands[0]);
        let right = self.read(statement.operands[1]);
        let (Some(left), Some(right)) = (left, right) else {
            panic!("a condition must compare numbers");
        };
        match statement.comparison.as_str() {
            "==" => left == right,
            "!=" => left != right,
            "<" => left < right,
            ">" => left > right,
            _ => panic!("unknown comparison {}", statement.comparison),
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("target", "Tainted");
    t.legend("done", "Clean");
    t.legend("path", "On a reported flow");
    t.legend("visited", "Did not happen in the run");
    let program = Program::new(input);
    let mut columns = program.variables.clone();
    columns.push("ran".to_string());
    let mut table = t.table("code", &program.labels, &columns);
    let mut flows = t.table("flows", NO_LABELS, &["steps", "in the run"]);
    let mut analysis = StaticAnalysis::new(&program, &mut table, &mut flows, t);
    analysis.block(&program.body);
    let found = std::mem::take(&mut analysis.found);
    if found.is_empty() {
        t.note("No tainted value reaches a sink on any path through the program");
    }
    t.note("Now one real run of the program, to see which lines execute and what the sinks really receive");
    let mut real = Run::new(&program, &mut table);
    real.block(&program.body);
    let happened = std::mem::take(&mut real.happened);
    let mut confirmed = 0;
    for k in 0..found.len() {
        if happened.contains(&found[k]) {
            confirmed += 1;
            flows.set_text(k, 1, "yes");
            flows.mark(k, 1, "target");
        } else {
            flows.set_text(k, 1, "no");
            flows.mark(k, 1, "visited");
        }
    }
    t.set("flows reported", found.len());
    t.set("flows in the run", confirmed);
    if confirmed < found.len() {
        t.note(
            "A reported flow did not happen: the analysis follows both arms of every branch, whatever the condition \
             says. It may raise a false alarm, but it does not miss a flow",
        );
    }
}
