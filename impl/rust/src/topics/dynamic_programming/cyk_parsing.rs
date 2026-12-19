//! CYK parsing: decide whether a grammar in Chomsky normal form derives a sentence, shortest pieces first.

use algoviz::prelude::*;

struct Binary {
    head: usize, // head -> left right
    left: usize,
    right: usize,
}

struct Unary {
    head: usize, // head -> terminal
    terminal: char,
}

/// One row per nonterminal and one column per piece of the sentence, shortest pieces first.
/// A 1 in row A, column "aab" means that A derives "aab".
fn pieces(sentence: &str) -> Vec<String> {
    let n = sentence.len();
    let mut out = Vec::new();
    for length in 1..=n {
        let mut start = 0;
        while start + length <= n {
            out.push(sentence[start..start + length].to_string());
            start += 1;
        }
    }
    out
}

/// A grammar in Chomsky normal form. Every rule is either A -> B C (`binary`, as indices into
/// `nonterminals`) or A -> a (`unary`: a nonterminal index and one character). The first
/// nonterminal is the start symbol.
struct Parser<'a> {
    t: &'a Tracer,
    nonterminals: &'a [String],
    binary: Vec<Binary>,
    unary: Vec<Unary>,
    n: usize,
    derives: TracedGrid,
    words: TracedText,
}

impl<'a> Parser<'a> {
    fn new(t: &'a Tracer, nonterminals: &'a [String], binary: Vec<Binary>, unary: Vec<Unary>, sentence: &str) -> Self {
        let derives = t.table("derives", nonterminals, &pieces(sentence));
        let words = t.text("sentence", sentence);
        Parser {
            t,
            nonterminals,
            binary,
            unary,
            n: sentence.len(),
            derives,
            words,
        }
    }

    /// The column of the piece that starts at `start` and is `length` characters long.
    fn column(&self, start: usize, length: usize) -> usize {
        let mut before = 0;
        for shorter in 1..length {
            before += self.n - shorter + 1; // the number of pieces that are `shorter` long
        }
        before + start
    }

    /// Fill the table and report whether the start symbol derives the whole sentence.
    fn parse(&mut self) -> bool {
        for start in 0..self.n {
            let ch = self.words.get(start);
            for k in 0..self.unary.len() {
                if self.unary[k].terminal == ch {
                    let column = self.column(start, 1);
                    self.derives.set(self.unary[k].head, column, 1);
                }
            }
        }

        for length in 2..=self.n {
            let mut start = 0;
            while start + length <= self.n {
                let piece = self.column(start, length);
                for split in 1..length {
                    // the first `split` characters, then the rest
                    self.words.range("left", start, start + split - 1);
                    self.words.range("right", start + split, start + length - 1);
                    let first = self.column(start, split);
                    let rest = self.column(start + split, length - split);
                    for k in 0..self.binary.len() {
                        let rule = &self.binary[k];
                        if self.derives.value(rule.head, piece) == 0
                            && self.derives.get(rule.left, first) == 1
                            && self.derives.get(rule.right, rest) == 1
                        {
                            let head = rule.head;
                            self.derives.set(head, piece, 1); // head -> left right fits this split
                        }
                    }
                }
                start += 1;
            }
        }
        self.words.range("left", 1, 0);
        self.words.range("right", 1, 0);

        let whole = self.column(0, self.n);
        if self.derives.value(0, whole) == 0 {
            self.derives.mark(0, whole, "rejected");
            self.t.set("accepted", "no");
            return false;
        }
        self.t.set("accepted", "yes");
        let mut tree = self.t.nodes("parse tree", "tree");
        let root = tree.create_labelled(0, &self.nonterminals[0]);
        self.grow(&mut tree, root, 0, 0, self.n);
        true
    }

    /// Hang below `node` one way in which nonterminal `head` derives the piece, and mark the cells it uses.
    fn grow(&self, tree: &mut TracedNodes, node: Node, head: usize, start: usize, length: usize) {
        self.derives.mark(head, self.column(start, length), "path");
        if length == 1 {
            let leaf = tree.create_labelled(0, &self.words.peek(start).to_string());
            tree.set_children(node, vec![leaf]);
            return;
        }
        for split in 1..length {
            let first = self.column(start, split);
            let rest = self.column(start + split, length - split);
            for rule in &self.binary {
                if rule.head == head
                    && self.derives.value(rule.left, first) == 1
                    && self.derives.value(rule.right, rest) == 1
                {
                    let left_node = tree.create_labelled(0, &self.nonterminals[rule.left]);
                    let right_node = tree.create_labelled(0, &self.nonterminals[rule.right]);
                    tree.set_children(node, vec![left_node, right_node]);
                    self.grow(tree, left_node, rule.left, start, split);
                    self.grow(tree, right_node, rule.right, start + split, length - split);
                    return;
                }
            }
        }
    }
}

/// The grammar in one line, such as "S -> A B | B C; A -> a".
fn describe(nonterminals: &[String], binary: &[Binary], unary: &[Unary]) -> String {
    let mut out = String::new();
    for k in 0..nonterminals.len() {
        let mut options = Vec::new();
        for rule in binary {
            if rule.head == k {
                options.push(format!("{} {}", nonterminals[rule.left], nonterminals[rule.right]));
            }
        }
        for rule in unary {
            if rule.head == k {
                options.push(rule.terminal.to_string());
            }
        }
        if options.is_empty() {
            continue;
        }
        if !out.is_empty() {
            out += "; ";
        }
        out += &format!("{} ->", nonterminals[k]);
        for (i, option) in options.iter().enumerate() {
            out += if i == 0 { " " } else { " | " };
            out += option;
        }
    }
    out
}

fn index_of(names: &[String], name: &str) -> usize {
    names.iter().position(|n| n == name).unwrap_or(names.len())
}

/// Does the grammar derive the sentence? Rules come as names: ["S", "A", "B"] is S -> A B and
/// ["A", "a"] is A -> a. The sentence has at least one character.
fn cyk(nonterminals: &[String], binary: &Json, unary: &Json, sentence: &str, t: &Tracer) -> bool {
    let mut binary_rules = Vec::new();
    for rule in binary.as_array() {
        binary_rules.push(Binary {
            head: index_of(nonterminals, rule[0].as_str()),
            left: index_of(nonterminals, rule[1].as_str()),
            right: index_of(nonterminals, rule[2].as_str()),
        });
    }
    let mut unary_rules = Vec::new();
    for rule in unary.as_array() {
        unary_rules.push(Unary {
            head: index_of(nonterminals, rule[0].as_str()),
            terminal: rule[1].as_str().chars().next().unwrap(),
        });
    }
    t.note(format!(
        "Grammar: {}",
        describe(nonterminals, &binary_rules, &unary_rules)
    ));
    Parser::new(t, nonterminals, binary_rules, unary_rules, sentence).parse()
}

pub fn run(input: &Json, t: &Tracer) {
    let nonterminals = input["nonterminals"].as_string_vec();
    cyk(
        &nonterminals,
        &input["binary"],
        &input["unary"],
        input["sentence"].as_str(),
        t,
    );
}
