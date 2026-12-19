//! LR parsing: build the SLR(1) table of a grammar from its LR(0) item sets, then parse by shifting
//! tokens onto a stack and reducing the top of the stack by a rule whenever the table says so.

use algoviz::prelude::*;

/// Capital letters are nonterminals; every other character is a terminal.
fn is_nonterminal(symbol: u8) -> bool {
    symbol.is_ascii_uppercase()
}

/// head -> body. A symbol is one character; only the start rule's head, such as E', has two.
struct Rule {
    head: String,
    body: Vec<u8>,
}

/// A rule with a mark in its body that says how much of it has been read: (rule, dot).
type Item = (usize, usize);

/// The SLR(1) parsing table of a grammar.
///
/// The grammar is given as rules with a non-empty body; the head of the first is the start symbol S.
/// Rule 0, S' -> S, is added in front. A state is a set of items.
///
/// action[state][terminal] is "s7" (shift and go to state 7), "r3" (reduce by rule 3), "acc" or ""
/// (error); go_to[state][nonterminal] is a state or None. A cell that would need two different actions
/// is a conflict.
struct Table {
    t: Tracer,
    rules: Vec<Rule>,
    terminals: Vec<u8>,
    nonterminals: Vec<u8>,
    action: Vec<Vec<String>>,
    go_to: Vec<Vec<Option<usize>>>,
    conflicts: usize,
    states: Vec<Vec<Item>>,
    kernels: Vec<Vec<Item>>,
    moves: Vec<Vec<(u8, usize)>>, // from each state: (symbol, state it leads to)
    follow: Vec<Vec<bool>>,
    grid: Option<TracedGrid>,
}

fn find(symbols: &[u8], symbol: u8) -> Option<usize> {
    symbols.iter().position(|&s| s == symbol)
}

impl Table {
    fn new(grammar: Vec<Rule>, t: &Tracer) -> Table {
        let start = grammar[0].head.clone();
        let mut table = Table {
            t: t.clone(),
            rules: vec![Rule { head: format!("{start}'"), body: start.clone().into_bytes() }],
            terminals: Vec::new(),
            nonterminals: Vec::new(),
            action: Vec::new(),
            go_to: Vec::new(),
            conflicts: 0,
            states: Vec::new(),
            kernels: Vec::new(),
            moves: Vec::new(),
            follow: Vec::new(),
            grid: None,
        };
        for rule in &grammar {
            if rule.head.len() != 1 || !is_nonterminal(rule.head.as_bytes()[0]) {
                panic!("the head of a rule must be one capital letter");
            }
            if rule.body.is_empty() || rule.body.contains(&b'$') {
                panic!("the body of a rule must not be empty or contain $, which marks the end of the input");
            }
            let head = rule.head.as_bytes()[0];
            if find(&table.nonterminals, head).is_none() {
                table.nonterminals.push(head);
            }
        }
        for rule in &grammar {
            for &symbol in &rule.body {
                if !is_nonterminal(symbol) && find(&table.terminals, symbol).is_none() {
                    table.terminals.push(symbol);
                }
                if is_nonterminal(symbol) && find(&table.nonterminals, symbol).is_none() {
                    panic!("{} has no rule", symbol as char);
                }
            }
        }
        table.rules.extend(grammar);
        table.terminals.push(b'$'); // the end of the input
        table.build_states();
        table.follow = table.follow_sets();
        table
    }

    fn rule_text(&self, rule: usize) -> String {
        format!("{} → {}", self.rules[rule].head, String::from_utf8_lossy(&self.rules[rule].body))
    }

    fn head_of(&self, rule: usize) -> u8 {
        self.rules[rule].head.as_bytes()[0]
    }

    /// Write the table. A move over a terminal is a shift, a move over a nonterminal a goto, and an item
    /// with the dot at its end a reduction on every terminal that can follow its head. Returns the number
    /// of conflicts.
    fn fill(&mut self) -> usize {
        let rows: Vec<String> = (0..self.states.len())
            .map(|k| {
                let items: Vec<String> = self.kernels[k].iter().map(|&item| self.item_text(item)).collect();
                format!("{k}: {}", items.join("  "))
            })
            .collect();
        let columns: Vec<String> =
            self.terminals.iter().chain(&self.nonterminals).map(|&symbol| (symbol as char).to_string()).collect();
        self.grid = Some(self.t.table("table", &rows, &columns));
        let width = self.terminals.len();
        for k in 0..self.states.len() {
            self.action.push(vec![String::new(); width]);
            self.go_to.push(vec![None; self.nonterminals.len()]);
            for (symbol, target) in self.moves[k].clone() {
                if is_nonterminal(symbol) {
                    let column = find(&self.nonterminals, symbol).unwrap();
                    self.go_to[k][column] = Some(target);
                    self.grid_mut().set(k, width + column, target);
                } else {
                    let column = find(&self.terminals, symbol).unwrap();
                    self.put(k, column, format!("s{target}"));
                }
            }
            for (rule, dot) in self.states[k].clone() {
                if dot < self.rules[rule].body.len() {
                    continue;
                }
                if rule == 0 {
                    self.put(k, width - 1, "acc".to_string());
                    continue;
                }
                let a = find(&self.nonterminals, self.head_of(rule)).unwrap();
                for x in 0..width {
                    if self.follow[a][x] {
                        self.put(k, x, format!("r{rule}"));
                    }
                }
            }
        }
        self.conflicts
    }

    fn grid_mut(&mut self) -> &mut TracedGrid {
        self.grid.as_mut().expect("the table is filled first")
    }

    /// Record that the parser looks at a cell of the table.
    fn look(&self, state: usize, column: usize) {
        self.grid.as_ref().expect("the table is filled first").get(state, column);
    }

    fn item_text(&self, (rule, dot): Item) -> String {
        let rule = &self.rules[rule];
        let body = String::from_utf8_lossy(&rule.body);
        format!("{}→{}·{}", rule.head, &body[..dot], &body[dot..])
    }

    /// A dot before a nonterminal means one of its rules may start here: add each with the dot in front.
    fn closure(&self, kernel: &[Item]) -> Vec<Item> {
        let mut items = kernel.to_vec();
        let mut k = 0;
        while k < items.len() {
            let (rule, dot) = items[k];
            let body = &self.rules[rule].body;
            if dot < body.len() && is_nonterminal(body[dot]) {
                for r in 1..self.rules.len() {
                    if self.head_of(r) == body[dot] && !items.contains(&(r, 0)) {
                        items.push((r, 0));
                    }
                }
            }
            k += 1;
        }
        items
    }

    /// The symbol after the dot of an item, or None if the dot is at the end.
    fn next_symbol(&self, (rule, dot): Item) -> Option<u8> {
        self.rules[rule].body.get(dot).copied()
    }

    /// The LR(0) automaton: from each state, moving the dot over a symbol leads to another state.
    fn build_states(&mut self) {
        self.kernels.push(vec![(0, 0)]);
        self.states.push(self.closure(&[(0, 0)]));
        let mut k = 0;
        while k < self.states.len() {
            let items = self.states[k].clone();
            let mut symbols = Vec::new();
            for &item in &items {
                if let Some(symbol) = self.next_symbol(item)
                    && !symbols.contains(&symbol)
                {
                    symbols.push(symbol);
                }
            }
            let mut moves = Vec::new();
            for symbol in symbols {
                let mut kernel: Vec<Item> = items
                    .iter()
                    .filter(|&&item| self.next_symbol(item) == Some(symbol))
                    .map(|&(rule, dot)| (rule, dot + 1))
                    .collect();
                kernel.sort();
                let target = match self.kernels.iter().position(|known| *known == kernel) {
                    Some(known) => known,
                    None => {
                        self.states.push(self.closure(&kernel));
                        self.kernels.push(kernel);
                        self.kernels.len() - 1
                    }
                };
                moves.push((symbol, target));
            }
            self.moves.push(moves);
            k += 1;
        }
    }

    /// follow[A][a]: terminal a can come directly after nonterminal A in some sentence.
    ///
    /// No rule has an empty body, so what a symbol can start with is simple: a terminal starts with
    /// itself, a nonterminal with whatever the first symbol of one of its rules starts with.
    fn follow_sets(&self) -> Vec<Vec<bool>> {
        let count = self.nonterminals.len();
        let width = self.terminals.len();
        let nonterminal = |symbol: u8| find(&self.nonterminals, symbol).unwrap();
        let mut first = vec![vec![false; width]; count];
        let mut changed = true;
        while changed {
            changed = false;
            for r in 1..self.rules.len() {
                let a = nonterminal(self.head_of(r));
                let start = self.rules[r].body[0];
                for x in 0..width {
                    let starts =
                        if is_nonterminal(start) { first[nonterminal(start)][x] } else { start == self.terminals[x] };
                    if starts && !first[a][x] {
                        first[a][x] = true;
                        changed = true;
                    }
                }
            }
        }
        let mut follow = vec![vec![false; width]; count];
        follow[0][width - 1] = true; // the end of the input can follow the start symbol
        changed = true;
        while changed {
            changed = false;
            for r in 1..self.rules.len() {
                let body = &self.rules[r].body;
                let a = nonterminal(self.head_of(r));
                for k in 0..body.len() {
                    if !is_nonterminal(body[k]) {
                        continue;
                    }
                    let b = nonterminal(body[k]);
                    for x in 0..width {
                        let after = if k + 1 == body.len() {
                            follow[a][x]
                        } else if is_nonterminal(body[k + 1]) {
                            first[nonterminal(body[k + 1])][x]
                        } else {
                            body[k + 1] == self.terminals[x]
                        };
                        if after && !follow[b][x] {
                            follow[b][x] = true;
                            changed = true;
                        }
                    }
                }
            }
        }
        follow
    }

    /// Enter an action. A cell that already holds another one is a conflict; the first stays.
    fn put(&mut self, state: usize, column: usize, wanted: String) {
        let existing = self.action[state][column].clone();
        if existing.is_empty() {
            self.grid_mut().set_text(state, column, &wanted);
            self.action[state][column] = wanted;
            return;
        }
        self.conflicts += 1;
        let both_letters = format!("{}/{}", &existing[..1], &wanted[..1]);
        self.grid_mut().set_text(state, column, &both_letters);
        self.grid_mut().mark(state, column, "target");
        let both = if existing == "acc" {
            "accept".to_string()
        } else if existing.starts_with('s') {
            "shift".to_string()
        } else {
            format!("reduce by {}", self.rule_text(existing[1..].parse().unwrap()))
        };
        self.t.note(format!(
            "Conflict in state {state} on {}: {both}, or reduce by {}? One lookahead token cannot decide",
            self.terminals[column] as char,
            self.rule_text(wanted[1..].parse().unwrap())
        ));
    }
}

/// A node of the parse tree: a symbol's view in the picture. (Its children are links of the view.)
#[derive(Clone, Copy)]
struct Tree {
    view: Node,
}

/// A shift-reduce parser driven by a table without conflicts. The state on top of the stack and the
/// next token select an action, until the table says accept or has no entry. Returns whether the
/// input is a sentence of the grammar.
fn parse(table: &Table, words: &TracedText, t: &Tracer) -> bool {
    let mut states = t.stack("states");
    let mut symbols = t.symbol_stack("symbols");
    let mut nodes = t.nodes("parse tree", "tree");
    let mut forest: Vec<Tree> = Vec::new(); // the tree of each symbol on the stack
    let width = table.terminals.len();
    states.push(0usize);
    let mut position = 0;
    loop {
        words.pointer("next", position);
        let token = words.peek(position) as u8;
        let state = states.top();
        let column = find(&table.terminals, token);
        let mut action = "";
        if let Some(column) = column {
            table.look(state, column);
            action = &table.action[state][column];
        }
        if action == "acc" {
            nodes.mark(forest.last().unwrap().view, "done");
            t.note("The whole input has been reduced to the start symbol: accepted");
            return true;
        }
        if action.is_empty() {
            words.mark(position, "target");
            let expected: Vec<String> = (0..width)
                .filter(|&x| !table.action[state][x].is_empty())
                .map(|x| (table.terminals[x] as char).to_string())
                .collect();
            let seen = if position == words.size() - 1 {
                "the end of the input".to_string()
            } else {
                format!("'{}'", token as char)
            };
            t.note(format!(
                "Syntax error at position {}: found {seen}, expected {}",
                position + 1,
                expected.join(" or ")
            ));
            return false;
        }
        if let Some(target) = action.strip_prefix('s') {
            let symbol = (token as char).to_string();
            symbols.push(&symbol);
            states.push(target.parse().unwrap());
            forest.push(Tree { view: nodes.create_labelled(0, &symbol) });
            words.mark(position, "done");
            position += 1;
            continue;
        }
        let rule: usize = action[1..].parse().unwrap();
        let head = &table.rules[rule].head;
        let length = table.rules[rule].body.len();
        t.set("reduce", table.rule_text(rule));
        let kids: Vec<Tree> = forest[forest.len() - length..].to_vec();
        for _ in 0..length {
            symbols.pop();
            states.pop();
            forest.pop();
        }
        let parent = Tree { view: nodes.create_labelled(0, head) };
        for (k, kid) in kids.iter().enumerate() {
            nodes.set_child(parent.view, &k.to_string(), kid.view);
        }
        let exposed = states.top();
        let goto_column = find(&table.nonterminals, head.as_bytes()[0]).unwrap();
        table.look(exposed, width + goto_column);
        symbols.push(head);
        states.push(table.go_to[exposed][goto_column].unwrap());
        forest.push(parent);
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("target", "Conflict or syntax error");
    t.legend("done", "Read");
    let rules: Vec<Rule> = input["rules"]
        .as_array()
        .iter()
        .map(|rule| Rule { head: rule[0].as_str().to_string(), body: rule[1].as_str().as_bytes().to_vec() })
        .collect();
    if rules.is_empty() {
        panic!("a grammar needs at least one rule");
    }
    let sentence = input["input"].as_str();
    if sentence.contains('$') {
        panic!("$ marks the end of the input and cannot be part of it");
    }
    let words = t.text("input", format!("{sentence}$"));
    let mut table = Table::new(rules, t);
    for rule in 1..table.rules.len() {
        t.set(format!("rule {rule}"), table.rule_text(rule));
    }
    let conflicts = table.fill();
    if conflicts > 0 {
        t.note(format!(
            "{conflicts} conflict{}: a cell of the table would need two actions, so the grammar is not SLR(1) and no \
             parser can be built from it",
            if conflicts == 1 { "" } else { "s" }
        ));
        t.set("accepted", "no parser");
        return;
    }
    let accepted = parse(&table, &words, t);
    t.set("accepted", if accepted { "yes" } else { "no" });
}
