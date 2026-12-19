//! Regular expressions by Thompson's construction: compile the expression to an NFA, then follow every path at once.

use algoviz::prelude::*;

#[derive(Clone, Copy, PartialEq)]
enum Kind {
    Char,
    Cat,
    Alt,
    Star,
    Plus,
    Opt,
}

/// A node of the expression's syntax tree.
struct Tree {
    kind: Kind,
    at: i64, // where its character or operator stands in the expression; -1 for Cat
    left: Option<Box<Tree>>,
    right: Option<Box<Tree>>,
    state: usize, // the state made for it; Cat makes none
    width: i64,   // the room its states take in the drawing: columns,
    height: i64,  // and half rows
}

impl Tree {
    fn new(kind: Kind, at: i64, left: Option<Box<Tree>>, right: Option<Box<Tree>>) -> Box<Tree> {
        let (width, height);
        if kind == Kind::Char {
            width = 1;
            height = 2;
        } else if kind == Kind::Cat {
            // side by side
            let (l, r) = (left.as_ref().unwrap(), right.as_ref().unwrap());
            width = l.width + r.width;
            height = l.height.max(r.height);
        } else if kind == Kind::Alt {
            // the split state, then one side above the other
            let (l, r) = (left.as_ref().unwrap(), right.as_ref().unwrap());
            width = 1 + l.width.max(r.width);
            height = l.height + r.height;
        } else {
            // a repetition: the split state under the body
            let l = left.as_ref().unwrap();
            width = l.width;
            height = l.height + 2;
        }
        Box::new(Tree { kind, at, left, right, state: 0, width, height })
    }

    fn left(&self) -> &Tree {
        self.left.as_ref().unwrap()
    }

    fn right(&self) -> &Tree {
        self.right.as_ref().unwrap()
    }
}

/// Reads an expression made of characters, `|`, `*`, `+`, `?` and parentheses.
///
/// alternation = sequence { "|" sequence };  sequence = repeat { repeat };
/// repeat = atom { "*" | "+" | "?" };  atom = character | "(" alternation ")".
/// The expression is taken to be well formed.
struct Parser<'a> {
    source: &'a [u8],
    pos: usize,
}

impl Parser<'_> {
    fn alternation(&mut self) -> Box<Tree> {
        let mut tree = self.sequence();
        while self.peek() == b'|' {
            let at = self.pos as i64;
            self.pos += 1;
            let right = self.sequence();
            tree = Tree::new(Kind::Alt, at, Some(tree), Some(right));
        }
        tree
    }

    /// The next character, or 0 at the end.
    fn peek(&self) -> u8 {
        if self.pos < self.source.len() { self.source[self.pos] } else { 0 }
    }

    fn sequence(&mut self) -> Box<Tree> {
        let mut tree = self.repeat();
        while self.peek() != 0 && self.peek() != b'|' && self.peek() != b')' {
            let right = self.repeat();
            tree = Tree::new(Kind::Cat, -1, Some(tree), Some(right));
        }
        tree
    }

    fn repeat(&mut self) -> Box<Tree> {
        let mut tree = self.atom();
        while self.peek() == b'*' || self.peek() == b'+' || self.peek() == b'?' {
            let kind = match self.peek() {
                b'*' => Kind::Star,
                b'+' => Kind::Plus,
                _ => Kind::Opt,
            };
            tree = Tree::new(kind, self.pos as i64, Some(tree), None);
            self.pos += 1;
        }
        tree
    }

    fn atom(&mut self) -> Box<Tree> {
        if self.peek() == b'(' {
            self.pos += 1;
            let tree = self.alternation();
            self.pos += 1; // the closing parenthesis
            return tree;
        }
        let tree = Tree::new(Kind::Char, self.pos as i64, None, None);
        self.pos += 1;
        tree
    }
}

/// A loose arrow: (state, 0) is the state's arrow `out`; (state, 1) is `out1`.
type Exit = (usize, usize);

/// A piece of the machine under construction: where it starts, and its arrows that lead nowhere yet.
struct Fragment {
    start: usize,
    exits: Vec<Exit>,
}

/// The machine. States are numbered from 0 in the order they are made.
///
/// A character state reads its character and moves on along `out`. A split state reads
/// nothing and moves on along both `out` and `out1`. The accepting state has no arrow.
struct Nfa<'a> {
    regex: &'a TracedText,
    graph: Option<TracedGraph>,
    label: Vec<String>, // what a state shows: its character, its operator, or "ok"
    reads: Vec<u8>,
    out: Vec<Option<usize>>,
    out1: Vec<Option<usize>>,
    column: Vec<i64>, // where the state is drawn
    row: Vec<i64>,
    seen: Vec<i64>, // the last step at which each state was reached
    start: usize,
    accept: usize,
}

impl<'a> Nfa<'a> {
    fn new(regex: &'a TracedText, t: &Tracer) -> Nfa<'a> {
        let source = regex.as_str().as_bytes().to_vec();
        let mut tree = Parser { source: &source, pos: 0 }.alternation();
        let mut nfa = Nfa {
            regex,
            graph: None,
            label: Vec::new(),
            reads: Vec::new(),
            out: Vec::new(),
            out1: Vec::new(),
            column: Vec::new(),
            row: Vec::new(),
            seen: Vec::new(),
            start: 0,
            accept: 0,
        };
        let whole = nfa.build(&mut tree, &source);
        nfa.accept = nfa.add_state("ok", 0, -1);
        nfa.patch(&whole.exits, nfa.accept);
        nfa.start = whole.start;

        nfa.place(&tree, 0, 0);
        nfa.column[nfa.accept] = tree.width;
        nfa.row[nfa.accept] = tree.height / 2;
        nfa.graph = Some(t.graph("nfa", &nfa.drawing(tree.width, tree.height)));
        t.note("A letter state reads its letter and moves on; an operator state moves on without reading");
        nfa.seen = vec![-1; nfa.label.len()];
        nfa
    }

    fn graph(&self) -> &TracedGraph {
        self.graph.as_ref().unwrap()
    }

    /// Does the expression match the whole text? Keeps the set of states the machine could be in.
    fn matches(&mut self, text: &TracedText, t: &Tracer) -> bool {
        let mut current = Vec::new();
        self.reach(self.start, 0, &mut current);
        for &state in &current {
            self.graph().mark_node(state, "active");
        }
        t.set("active", current.len());
        for i in 0..text.size() as i64 {
            text.pointer("i", i);
            let letter = text.get(i) as u8;
            let mut reached = Vec::new();
            for &state in &current {
                if self.reads[state] == letter {
                    let next = self.out[state].unwrap();
                    self.graph().inspect(state, next);
                    self.reach(next, i + 1, &mut reached);
                }
            }
            for &state in &current {
                if self.seen[state] != i + 1 {
                    self.graph().mark_node(state, "idle");
                }
            }
            for &state in &reached {
                self.graph().mark_node(state, "active");
            }
            current = reached;
            t.set("active", current.len());
            if current.is_empty() {
                t.note("No state is left: no text that begins like this can match");
                return false;
            }
        }
        if current.contains(&self.accept) {
            self.graph().mark_node(self.accept, "done");
            t.note("The text has been read and ok is among the states: it matches");
            return true;
        }
        t.note("The text has been read and ok is not among the states: no match");
        false
    }

    /// `reads` is the character the state reads, or 0 if it reads nothing.
    fn add_state(&mut self, label: &str, reads: u8, at: i64) -> usize {
        self.label.push(label.to_string());
        self.reads.push(reads);
        self.out.push(None);
        self.out1.push(None);
        self.column.push(0);
        self.row.push(0);
        if at >= 0 {
            self.regex.mark(at, "done");
        }
        self.label.len() - 1
    }

    /// Point every loose arrow at the target.
    fn patch(&mut self, exits: &[Exit], target: usize) {
        for &(state, which) in exits {
            if which == 0 {
                self.out[state] = Some(target);
            } else {
                self.out1[state] = Some(target);
            }
        }
    }

    /// Thompson's construction: one case for each kind of node, working upwards from the characters.
    fn build(&mut self, tree: &mut Tree, source: &[u8]) -> Fragment {
        if tree.kind == Kind::Char {
            let ch = source[tree.at as usize];
            let state = self.add_state(&(ch as char).to_string(), ch, tree.at);
            tree.state = state;
            return Fragment { start: state, exits: vec![(state, 0)] };
        }
        let left = self.build(tree.left.as_mut().unwrap(), source);
        if tree.kind == Kind::Cat {
            // left, then right
            let right = self.build(tree.right.as_mut().unwrap(), source);
            self.patch(&left.exits, right.start);
            return Fragment { start: left.start, exits: right.exits };
        }
        if tree.kind == Kind::Alt {
            // a split state chooses left or right
            let right = self.build(tree.right.as_mut().unwrap(), source);
            let state = self.add_state("|", 0, tree.at);
            tree.state = state;
            self.out[state] = Some(left.start);
            self.out1[state] = Some(right.start);
            let mut exits = left.exits;
            exits.extend(right.exits);
            return Fragment { start: state, exits };
        }
        // The three repetitions: a split state either enters the body or leaves.
        let state = self.add_state(&(source[tree.at as usize] as char).to_string(), 0, tree.at);
        tree.state = state;
        self.out[state] = Some(left.start);
        if tree.kind == Kind::Opt {
            // the body once, or not at all
            let mut exits = left.exits;
            exits.push((state, 1));
            return Fragment { start: state, exits };
        }
        self.patch(&left.exits, state); // after the body, back to the choice
        if tree.kind == Kind::Star {
            // the choice comes first: the body may be skipped
            return Fragment { start: state, exits: vec![(state, 1)] };
        }
        Fragment { start: left.start, exits: vec![(state, 1)] } // plus: the body comes first
    }

    /// Lay the states out left to right in the order the text meets them, in a box whose corner is given.
    ///
    /// The two sides of an alternation go above one another, and the split state of a
    /// repetition goes under the body it repeats.
    fn place(&mut self, tree: &Tree, column: i64, row: i64) {
        if tree.kind == Kind::Char {
            self.column[tree.state] = column;
            self.row[tree.state] = row + 1;
        } else if tree.kind == Kind::Cat {
            self.place(tree.left(), column, row + (tree.height - tree.left().height) / 2);
            self.place(tree.right(), column + tree.left().width, row + (tree.height - tree.right().height) / 2);
        } else if tree.kind == Kind::Alt {
            self.column[tree.state] = column;
            self.row[tree.state] = row + tree.height / 2;
            self.place(tree.left(), column + 1, row);
            self.place(tree.right(), column + 1, row + tree.left().height);
        } else {
            self.place(tree.left(), column, row);
            self.column[tree.state] = if tree.kind == Kind::Plus { column + tree.width - 1 } else { column };
            self.row[tree.state] = row + tree.left().height + 1;
        }
    }

    /// The machine in the standard graph shape. A node's label is what the state reads, or its operator.
    fn drawing(&self, columns: i64, rows: i64) -> Json {
        let mut nodes = Vec::new();
        let mut edges = Vec::new();
        for s in 0..self.label.len() {
            let x = 0.04 + 0.92 * self.column[s] as f64 / columns as f64;
            let y = 0.5 + 0.4 * (2 * self.row[s] - rows) as f64 / 1.max(rows - 2) as f64;
            nodes.push(Json::object(vec![
                ("label", Json::from(&self.label[s])),
                ("x", Json::from(x)),
                ("y", Json::from(y)),
            ]));
            if let Some(out) = self.out[s] {
                edges.push(Json::from(vec![s, out]));
            }
            if let Some(out1) = self.out1[s] {
                edges.push(Json::from(vec![s, out1]));
            }
        }
        Json::object(vec![("directed", Json::from(true)), ("nodes", Json::from(nodes)), ("edges", Json::from(edges))])
    }

    /// Add a state to the set being gathered. A split state is passed through at once, along both arrows.
    fn reach(&mut self, state: usize, step: i64, reached: &mut Vec<usize>) {
        if self.seen[state] == step {
            return;
        }
        self.seen[state] = step;
        if let Some(out1) = self.out1[state] {
            // only split states have a second arrow
            let out = self.out[state].unwrap();
            self.graph().inspect(state, out);
            self.reach(out, step, reached);
            self.graph().inspect(state, out1);
            self.reach(out1, step, reached);
            return;
        }
        reached.push(state);
        self.graph().mark_node(state, "frontier");
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let regex = t.text("regex", input["regex"].as_str());
    let text = t.text("text", input["text"].as_str());
    text.align(&regex, 0); // one picture: the text under the expression
    let mut nfa = Nfa::new(&regex, t);
    nfa.matches(&text, t);
}
