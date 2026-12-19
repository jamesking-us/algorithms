//! Earley parsing: decide whether a context-free grammar derives a string, filling one chart column of dotted rules per position.

use algoviz::prelude::*;

/// Capital letters are nonterminals; every other character is a terminal.
fn is_nonterminal(symbol: u8) -> bool {
    symbol.is_ascii_uppercase()
}

struct Rule {
    head: u8,
    body: Vec<u8>,
}

/// An item: a rule, how much of its body has been read, and the position where reading it began.
#[derive(Clone, Copy)]
struct Item {
    rule: usize,
    dot: usize,
    origin: usize,
}

/// A grammar given as rules (head, body), where the head is a capital letter and the body a
/// non-empty string of symbols. The head of the first rule is the start symbol.
///
/// An item is a rule with a dot in its body, saying how much of the body has been read, and an
/// origin, the position where reading the rule began. Column k of the chart holds the items that
/// are possible after reading the first k characters. The table has one row for each dotted rule
/// and one column for each position; a cell lists the origins of the items it holds.
struct Parser<'a> {
    rules: Vec<Rule>,
    words: &'a TracedText,
    t: &'a Tracer,
    n: usize,
    first_row: Vec<usize>, // the row of each rule with the dot at the start
    labels: Vec<String>,
    chart: TracedGrid,
    agenda: TracedSymbolStack,
    pending: Vec<Item>,            // the agenda's items
    columns: Vec<Vec<Item>>,       // items in the order added
    origins: Vec<Vec<Vec<usize>>>, // by row, then column
}

impl<'a> Parser<'a> {
    fn new(rules: Vec<Rule>, words: &'a TracedText, t: &'a Tracer) -> Parser<'a> {
        let n = words.size();
        let mut first_row = Vec::new();
        let mut labels = Vec::new();
        for rule in &rules {
            first_row.push(labels.len());
            for dot in 0..=rule.body.len() {
                labels.push(format!(
                    "{}→{}·{}",
                    rule.head as char,
                    String::from_utf8_lossy(&rule.body[..dot]),
                    String::from_utf8_lossy(&rule.body[dot..])
                ));
            }
        }
        let positions: Vec<String> = (0..=n).map(|k| k.to_string()).collect();
        let chart = t.table("chart", &labels, &positions);
        let agenda = t.symbol_stack("agenda");
        let origins = vec![vec![Vec::new(); n + 1]; labels.len()];
        Parser {
            rules,
            words,
            t,
            n,
            first_row,
            labels,
            chart,
            agenda,
            pending: Vec::new(),
            columns: vec![Vec::new(); n + 1],
            origins,
        }
    }

    fn parse(&mut self) -> bool {
        let start = self.rules[0].head;
        for r in 0..self.rules.len() {
            if self.rules[r].head == start {
                self.add(r, 0, 0, 0, 0);
            }
        }
        for k in 0..=self.n {
            if k > 0 {
                self.words.pointer("k", k);
                for item in self.columns[k].clone() {
                    // the items the scans put here wait their turn
                    self.agenda.push(&self.name(item.rule, item.dot, item.origin));
                    self.pending.push(item);
                }
            }
            while !self.agenda.is_empty() {
                self.agenda.pop();
                let item = self.pending.pop().unwrap();
                let row = self.row(item.rule, item.dot);
                self.chart.mark(row, k, "active");
                let body_len = self.rules[item.rule].body.len();
                if item.dot == body_len {
                    self.complete(item.rule, item.origin, k);
                } else if is_nonterminal(self.rules[item.rule].body[item.dot]) {
                    self.predict(self.rules[item.rule].body[item.dot], k);
                } else if k < self.n {
                    self.scan(item.rule, item.dot, item.origin, k);
                }
                self.chart.mark(row, k, "visited");
            }
            if k < self.n {
                if self.columns[k + 1].is_empty() {
                    self.words.mark(k, "rejected");
                    self.t.note(format!(
                        "No item in column {k} can read '{}': the input is rejected there",
                        self.words.peek(k)
                    ));
                    return false;
                }
                self.words.mark(k, "done");
            }
        }
        self.accept(start)
    }

    fn row(&self, rule: usize, dot: usize) -> usize {
        self.first_row[rule] + dot
    }

    fn name(&self, rule: usize, dot: usize, origin: usize) -> String {
        format!("({}, {origin})", self.labels[self.row(rule, dot)])
    }

    /// Put an item into a column of the chart, unless it is there already.
    fn add(&mut self, rule: usize, dot: usize, origin: usize, column: usize, current: usize) {
        let row = self.row(rule, dot);
        let here = &mut self.origins[row][column];
        if here.contains(&origin) {
            return;
        }
        here.push(origin);
        let mut sorted = here.clone();
        self.columns[column].push(Item { rule, dot, origin });
        sorted.sort();
        let shown = sorted.iter().map(|o| o.to_string()).collect::<Vec<_>>().join(",");
        self.chart.set_text(row, column, &shown);
        if column == current {
            self.agenda.push(&self.name(rule, dot, origin));
            self.pending.push(Item { rule, dot, origin });
        }
    }

    /// The dot is before a nonterminal: every rule for it may begin here.
    fn predict(&mut self, symbol: u8, k: usize) {
        for r in 0..self.rules.len() {
            if self.rules[r].head == symbol {
                self.add(r, 0, k, k, k);
            }
        }
    }

    /// The dot is before a terminal: if the next character is that terminal, step over it into the next column.
    fn scan(&mut self, rule: usize, dot: usize, origin: usize, k: usize) {
        if self.words.get(k) as u8 == self.rules[rule].body[dot] {
            self.add(rule, dot + 1, origin, k + 1, k);
        }
    }

    /// A rule was read in full from `origin` to k: every item at `origin` waiting for its head steps over it.
    fn complete(&mut self, rule: usize, origin: usize, k: usize) {
        let head = self.rules[rule].head;
        let waiting = self.columns[origin].clone();
        for item in waiting {
            let body = &self.rules[item.rule].body;
            if item.dot < body.len() && body[item.dot] == head {
                self.chart.get(self.row(item.rule, item.dot), origin);
                self.add(item.rule, item.dot + 1, item.origin, k, k);
            }
        }
    }

    /// Accepted if the last column holds a rule for the start symbol read in full from position 0.
    fn accept(&self, start: u8) -> bool {
        let mut accepted = false;
        for r in 0..self.rules.len() {
            let row = self.row(r, self.rules[r].body.len());
            let last = &self.origins[row][self.n];
            if self.rules[r].head == start && last.contains(&0) {
                self.chart.mark(row, self.n, "path");
                accepted = true;
            }
        }
        let symbol = start as char;
        if accepted {
            self.t.note(format!(
                "Column {} holds a rule for {symbol} read in full from position 0: the input is accepted",
                self.n
            ));
        } else {
            self.t.note(format!(
                "Column {} holds no rule for {symbol} read in full from position 0: the input is rejected",
                self.n
            ));
        }
        accepted
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "Being processed");
    t.legend("visited", "Processed");
    t.legend("path", "Accepting item");
    let rules: Vec<Rule> = input["rules"]
        .as_array()
        .iter()
        .map(|rule| Rule { head: rule[0].as_str().as_bytes()[0], body: rule[1].as_str().as_bytes().to_vec() })
        .collect();
    let words = t.text("input", input["input"].as_str());
    let mut parser = Parser::new(rules, &words, t);
    let accepted = parser.parse();
    t.set("accepted", if accepted { "yes" } else { "no" });
}
