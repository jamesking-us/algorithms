// Program synthesis by example: find an expression that maps every example input to its wanted output
// by enumerating expressions from the smallest up. Each new expression is built from two already kept
// and is judged by its outputs on the examples; one that behaves like an expression already kept is
// dropped, so that only one representative of each behaviour is ever built upon.
use algoviz::prelude::*;

fn apply(op: &str, a: i64, b: i64) -> i64 {
    if op == "+" {
        return a + b;
    }
    if op == "-" {
        return a - b;
    }
    if op == "*" {
        return a * b;
    }
    if op == "max" {
        return if a > b { a } else { b };
    }
    panic!("unknown operator: {op}");
}

// An input, a constant, or an operator applied to two smaller expressions of the bank.
#[derive(Clone, Default)]
struct Expression {
    text: String,
    size: usize,      // the number of inputs, constants and operators in it
    values: Vec<i64>, // its output on each example: its behaviour
    op: String,
    left: usize, // positions in the bank
    right: usize,
    argument: Option<usize>, // which input it is, if it is one
    constant: i64,
    row: Option<usize>, // its row in the table, if it is shown
}

#[derive(Clone)]
struct Example {
    args: Vec<i64>,
    want: i64,
}

fn examples_of(list: &Json) -> Vec<Example> {
    let mut examples = Vec::new();
    for item in list.as_array() {
        let args = item["args"].as_array().iter().map(|arg| arg.as_i64()).collect();
        examples.push(Example { args, want: item["want"].as_i64() });
    }
    examples
}

fn label(names: &[String], args: &[i64]) -> String {
    let mut text = String::new();
    for (k, name) in names.iter().enumerate() {
        text += &format!("{}{}={}", if k > 0 { ", " } else { "" }, name, args[k]);
    }
    text
}

fn labels(names: &[String], examples: &[Example], prefix: &str) -> Vec<String> {
    let mut result = Vec::new();
    for example in examples {
        result.push(format!("{prefix}{}", label(names, &example.args)));
    }
    result
}

struct Synthesiser {
    t: Tracer,
    names: Vec<String>,
    constants: Vec<i64>,
    operators: Vec<String>,
    examples: Vec<Example>,
    wanted: Vec<i64>,
    prune: bool,
    detail_size: usize,
    max_candidates: usize,
    capped: bool,
    bank: Vec<Expression>,
    sized: Vec<Vec<usize>>, // sized[s] lists the bank positions of the expressions of size s
    tried: usize,
    table: TracedGrid,
    sizes: TracedGrid,
}

impl Synthesiser {
    fn new(input: &Json, t: &Tracer) -> Synthesiser {
        let names = input["inputs"].as_string_vec();
        let operators = input["operators"].as_string_vec();
        let examples = examples_of(&input["examples"]);
        let table = t.table("bank", NO_LABELS, &labels(&names, &examples, ""));
        let sizes = t.table("sizes", NO_LABELS, &["tried", "kept"]);
        let mut search = Synthesiser {
            t: t.clone(),
            names,
            constants: Vec::new(),
            operators,
            examples,
            wanted: Vec::new(),
            prune: input["prune"].as_bool(),
            detail_size: input["detail_size"].as_usize(),
            max_candidates: input["max_candidates"].as_usize(),
            capped: false,
            bank: Vec::new(),
            sized: Vec::new(),
            tried: 0,
            table,
            sizes,
        };
        for constant in input["constants"].as_array() {
            search.constants.push(constant.as_i64());
        }
        for example in &search.examples {
            search.wanted.push(example.want);
        }
        let row = search.table.add_labelled_row("wanted");
        for k in 0..search.example_count() {
            search.table.set(row, k, search.wanted[k]);
            search.table.mark(row, k, "target");
        }
        search
    }

    // Give an expression a row in the table: its output on each example.
    fn show(&mut self, position: usize) {
        let row = self.table.add_labelled_row(&self.bank[position].text);
        self.bank[position].row = Some(row);
        for k in 0..self.example_count() {
            let value = self.bank[position].values[k];
            self.table.set(row, k, value);
            if value == self.wanted[k] {
                self.table.mark(row, k, "done");
            }
        }
    }

    // Grow expressions by size until one produces every wanted output. Returns its position in the
    // bank, or None if the size limit or the limit on candidates is reached first.
    fn search(&mut self, max_size: usize) -> Option<usize> {
        self.sized = vec![Vec::new(); max_size + 1];
        // a binary operator joins two odd sizes into an odd size
        for size in (1..=max_size).step_by(2) {
            let row = self.sizes.add_labelled_row(&format!("size {size}"));
            let tried_before = self.tried;
            let kept_before = self.bank.len();
            let found = self.grow(size, size <= self.detail_size);
            self.sizes.set(row, 0, self.tried - tried_before);
            self.sizes.set(row, 1, self.bank.len() - kept_before);
            self.t.set("tried", self.tried);
            self.t.set("kept", self.bank.len());
            if found {
                return Some(self.bank.len() - 1);
            }
            if self.capped {
                self.t.note(format!(
                    "Stopped at the limit of {} candidates, part of the way through size {}",
                    self.tried, size
                ));
                return None;
            }
            if size == self.detail_size && size < max_size {
                self.t.note("Larger sizes are built the same way: from here on only their counts are shown");
            }
        }
        self.t.note(format!("No expression of size {max_size} or less fits the examples"));
        None
    }

    // Run a kept expression on inputs it was not built from.
    fn value(&self, position: usize, args: &[i64]) -> i64 {
        let e = &self.bank[position];
        if let Some(argument) = e.argument {
            return args[argument];
        }
        if e.op.is_empty() {
            return e.constant;
        }
        let a = self.value(e.left, args);
        let b = self.value(e.right, args);
        apply(&e.op, a, b)
    }

    fn example_count(&self) -> usize {
        self.examples.len()
    }

    fn bracketed(e: &Expression) -> String {
        if e.size == 1 || e.op == "max" { e.text.clone() } else { format!("({})", e.text) }
    }

    fn combine(&self, op: &str, left: usize, right: usize) -> Expression {
        let a = &self.bank[left];
        let b = &self.bank[right];
        let mut e = Expression::default();
        for k in 0..self.examples.len() {
            e.values.push(apply(op, a.values[k], b.values[k]));
        }
        e.text = if op == "max" {
            format!("max({}, {})", a.text, b.text)
        } else {
            format!("{} {} {}", Self::bracketed(a), op, Self::bracketed(b))
        };
        e.size = a.size + b.size + 1;
        e.op = op.to_string();
        e.left = left;
        e.right = right;
        e
    }

    // The position of a kept expression with exactly these outputs, or None.
    fn twin(&self, values: &[i64]) -> Option<usize> {
        (0..self.bank.len()).find(|&position| self.bank[position].values == values)
    }

    // Judge one candidate by its behaviour: drop it if a kept expression already behaves the same,
    // otherwise keep it. Returns whether it is the program wanted.
    fn consider(&mut self, e: Expression, detailed: bool) -> bool {
        self.tried += 1;
        let same = if self.prune { self.twin(&e.values) } else { None };
        if let Some(same) = same {
            if detailed {
                let kept = &self.bank[same];
                self.t.set("candidate", format!("{} behaves like {}: dropped", e.text, kept.text));
                if let Some(row) = kept.row {
                    self.table.get(row, 0);
                }
            }
            return false;
        }
        let matches = e.values == self.wanted;
        let text = e.text.clone();
        let size = e.size;
        self.bank.push(e);
        self.sized[size].push(self.bank.len() - 1);
        if detailed {
            self.t.set("candidate", format!("{text}: kept"));
            self.show(self.bank.len() - 1);
        }
        matches
    }

    // Build and judge every candidate of one size, in a fixed order, stopping at the program wanted
    // (returns true) or at the limit on candidates (sets `capped`).
    fn grow(&mut self, size: usize, detailed: bool) -> bool {
        if size == 1 {
            for k in 0..self.names.len() {
                let mut e = Expression { text: self.names[k].clone(), size: 1, ..Expression::default() };
                for example in &self.examples {
                    e.values.push(example.args[k]);
                }
                e.argument = Some(k);
                if self.consider(e, detailed) {
                    return true;
                }
            }
            for c in 0..self.constants.len() {
                let constant = self.constants[c];
                let e = Expression {
                    text: constant.to_string(),
                    size: 1,
                    values: vec![constant; self.examples.len()],
                    constant,
                    ..Expression::default()
                };
                if self.consider(e, detailed) {
                    return true;
                }
            }
            return false;
        }
        // the sizes of the two parts add up to one less
        for left_size in (1..size - 1).step_by(2) {
            // Copies: the lists of this size's parts do not change, but the bank they point into grows.
            let lefts = self.sized[left_size].clone();
            let rights = self.sized[size - 1 - left_size].clone();
            for &left in &lefts {
                for &right in &rights {
                    for o in 0..self.operators.len() {
                        if self.tried == self.max_candidates {
                            self.capped = true;
                            return false;
                        }
                        let candidate = self.combine(&self.operators[o], left, right);
                        if self.consider(candidate, detailed) {
                            return true;
                        }
                    }
                }
            }
        }
        false
    }
}

// Search for a program, then run it on the held-out examples.
fn synthesise(input: &Json, t: &Tracer) {
    t.legend("target", "Wanted");
    t.legend("done", "Matches");
    t.legend("path", "Found");
    t.legend("frontier", "Wrong");
    let mut search = Synthesiser::new(input, t);
    let held_out = examples_of(&input["held_out"]);
    let mut rows = labels(&search.names, &search.examples, "");
    for row in labels(&search.names, &held_out, "held out: ") {
        rows.push(row);
    }
    let mut check = t.table("examples", &rows, &["want", "got"]);
    let mut all = search.examples.clone();
    all.extend(held_out.iter().cloned());
    for (k, example) in all.iter().enumerate() {
        check.set(k, 0, example.want);
    }
    let found = search.search(input["max_size"].as_usize());
    t.set("candidate", Json::Null);
    let Some(found) = found else {
        return;
    };
    if search.bank[found].row.is_none() {
        search.show(found);
    }
    let program_row = search.bank[found].row.unwrap();
    for k in 0..search.examples.len() {
        search.table.mark(program_row, k, "path");
    }
    t.note(format!("{} gives the wanted output on every example, and nothing smaller does", search.bank[found].text));
    let mut wrong = 0;
    for (k, example) in all.iter().enumerate() {
        let got = search.value(found, &example.args);
        check.set(k, 1, got);
        check.mark(k, 1, if got == example.want { "done" } else { "frontier" });
        if got != example.want {
            wrong += 1;
        }
    }
    if wrong > 0 {
        t.note(format!(
            "But it is wrong on {} of the {} held-out examples: it fits what it was shown, and that was not enough to pin the intended program down",
            wrong,
            held_out.len()
        ));
    } else if !held_out.is_empty() {
        t.note(format!("It is right on the {} held-out examples as well", held_out.len()));
    }
}

pub fn run(input: &Json, t: &Tracer) {
    synthesise(input, t);
}
