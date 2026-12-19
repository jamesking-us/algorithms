//! Recursive descent: one function per rule of the grammar, each calling the others, build the parse tree of an expression.

use algoviz::prelude::*;

/// The input does not follow the grammar.
struct ParseError;

/// Parses and evaluates expressions of single digits, +, -, * and parentheses.
///
///   expr   = term { ("+" | "-") term }
///   term   = factor { "*" factor }
///   factor = digit | "(" expr ")"
///
/// Each rule is a method. A call of a method adds a node for its rule under the node of the
/// rule that called it, so the tree grows as the calls go deeper.
struct Parser<'a> {
    text: &'a TracedText,
    t: &'a Tracer,
    tree: TracedNodes,
    pos: usize,
    pending: Vec<Node>, // the nodes of the rules still running, innermost last
}

impl<'a> Parser<'a> {
    fn new(text: &'a TracedText, t: &'a Tracer) -> Parser<'a> {
        Parser { text, t, tree: t.nodes("parse tree", "tree"), pos: 0, pending: Vec::new() }
    }

    /// The value of the whole input, or an error if it is not an expression.
    fn parse(&mut self) -> Result<i64, ParseError> {
        self.text.pointer("pos", 0);
        let value = self.expr(None)?;
        if self.pos < self.text.size() {
            return Err(self.fail("an operator or the end"));
        }
        Ok(value)
    }

    /// After an error, the rules still running fail too, innermost first.
    fn abandon(&mut self) {
        while let Some(node) = self.pending.pop() {
            self.tree.mark(node, "rejected");
            self.t.exit();
        }
    }

    /// The next character, or 0 at the end of the input.
    fn peek(&self) -> char {
        if self.pos < self.text.size() { self.text.get(self.pos) } else { '\0' }
    }

    /// A new node, hung under `parent` after its other children.
    fn add(&mut self, parent: Option<Node>, label: &str) -> Node {
        let node = self.tree.create_labelled(0, label);
        if let Some(parent) = parent {
            let mut children = self.tree.children(parent).to_vec();
            children.push(node);
            self.tree.set_children(parent, children);
        }
        node
    }

    fn open(&mut self, rule: &str, parent: Option<Node>) -> Node {
        self.t.enter(rule, &[("pos", self.pos.into())]);
        let node = self.add(parent, rule);
        self.tree.mark(node, "active");
        self.pending.push(node);
        node
    }

    fn close(&mut self, node: Node, value: i64) {
        self.tree.note(node, format!("={value}"));
        self.tree.mark(node, "done");
        self.pending.pop();
        self.t.exit();
    }

    /// Consume the next character, which the caller has checked, as a leaf of the tree.
    fn take(&mut self, parent: Node) -> char {
        let symbol = self.text.peek(self.pos);
        let leaf = self.add(Some(parent), &symbol.to_string());
        self.tree.mark(leaf, "done");
        self.text.mark(self.pos, "done");
        self.pos += 1;
        self.text.pointer("pos", self.pos);
        symbol
    }

    fn fail(&self, expected: &str) -> ParseError {
        if self.pos < self.text.size() {
            self.text.mark(self.pos, "rejected");
        }
        self.t.note(format!("Syntax error at position {}: expected {expected}", self.pos));
        ParseError
    }

    fn expr(&mut self, parent: Option<Node>) -> Result<i64, ParseError> {
        let node = self.open("expr", parent);
        let mut value = self.term(node)?;
        let mut ahead = self.peek();
        while ahead == '+' || ahead == '-' {
            let op = self.take(node);
            let right = self.term(node)?;
            value = if op == '+' { value + right } else { value - right };
            ahead = self.peek();
        }
        self.close(node, value);
        Ok(value)
    }

    fn term(&mut self, parent: Node) -> Result<i64, ParseError> {
        let node = self.open("term", Some(parent));
        let mut value = self.factor(node)?;
        while self.peek() == '*' {
            self.take(node);
            value *= self.factor(node)?;
        }
        self.close(node, value);
        Ok(value)
    }

    fn factor(&mut self, parent: Node) -> Result<i64, ParseError> {
        let node = self.open("factor", Some(parent));
        let ahead = self.peek();
        let value;
        if ahead == '(' {
            self.take(node);
            value = self.expr(Some(node))?;
            if self.peek() != ')' {
                return Err(self.fail(")"));
            }
            self.take(node);
        } else if ahead.is_ascii_digit() {
            value = self.take(node) as i64 - '0' as i64;
        } else {
            return Err(self.fail("a digit or ("));
        }
        self.close(node, value);
        Ok(value)
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "Being parsed");
    t.legend("done", "Parsed");
    t.legend("rejected", "Failed");
    let text = t.text("input", input["expression"].as_str());
    let mut parser = Parser::new(&text, t);
    match parser.parse() {
        Ok(value) => t.set("value", value),
        Err(ParseError) => parser.abandon(),
    }
}
