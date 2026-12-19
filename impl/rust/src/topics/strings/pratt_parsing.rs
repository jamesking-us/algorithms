//! Pratt parsing: one loop parses every operator. Each operator has a left and a right binding
//! power; the loop keeps extending the expression on its left while the next operator binds at
//! least as tightly as the caller asked for. The tree is then compiled to the bytecode of a stack
//! machine, which runs it.
//!
//! Expressions hold whole numbers, + - * ^, prefix minus, parentheses and calls of max, min and abs.

use std::collections::HashMap;

use algoviz::prelude::*;

const LEFT: usize = 0; // the columns of the binding power table
const RIGHT: usize = 1;
const ROWS: [&str; 5] = ["+ -", "*", "^", "prefix -", "call ("];
const ADD: usize = 0;
const MUL: usize = 1;
const POW: usize = 2;
const PREFIX: usize = 3;
const CALL: usize = 4;
const POWERS: [(i64, i64); 5] = [(10, 11), (20, 21), (31, 30), (0, 25), (40, 0)]; // ^ binds right to left: its right power is lower

fn opcode(op: &str) -> &'static str {
    match op {
        "+" => "add",
        "-" => "sub",
        "*" => "mul",
        _ => "pow",
    }
}

fn is_number(token: &str) -> bool {
    token.as_bytes().first().is_some_and(|c| c.is_ascii_digit())
}

fn is_name(token: &str) -> bool {
    token.as_bytes().first().is_some_and(|c| c.is_ascii_alphabetic())
}

struct Token {
    text: String,
    start: usize,
    end: usize, // inclusive
}

/// The tokens of the source, each with where it starts and ends (inclusive).
fn tokenize(source: &str) -> Vec<Token> {
    let s = source.as_bytes();
    let mut tokens = Vec::new();
    let mut i = 0;
    while i < s.len() {
        let start = i;
        let ch = s[i];
        if ch == b' ' {
            i += 1;
            continue;
        }
        if ch.is_ascii_digit() {
            while i < s.len() && s[i].is_ascii_digit() {
                i += 1;
            }
        } else if ch.is_ascii_alphabetic() {
            while i < s.len() && s[i].is_ascii_alphabetic() {
                i += 1;
            }
        } else {
            i += 1;
        }
        tokens.push(Token { text: source[start..i].to_string(), start, end: i - 1 });
    }
    tokens
}

/// Parses the tokens into a tree of nodes, reading binding powers from the table.
struct Parser<'a> {
    text: &'a TracedText,
    powers: &'a TracedGrid,
    t: &'a Tracer,
    tokens: Vec<Token>,
    next: usize,
    tree: TracedNodes,
    kinds: HashMap<usize, String>,  // what each node of the tree stands for, by node id
    labels: HashMap<usize, String>, // and the text it shows
}

impl<'a> Parser<'a> {
    fn new(text: &'a TracedText, powers: &'a TracedGrid, t: &'a Tracer) -> Parser<'a> {
        Parser {
            text,
            powers,
            t,
            tokens: tokenize(text.as_str()),
            next: 0,
            tree: t.nodes("tree", "tree"),
            kinds: HashMap::new(),
            labels: HashMap::new(),
        }
    }

    fn parse(&mut self) -> Node {
        let root = self.expression(0);
        if self.next < self.tokens.len() {
            panic!("unexpected {} after the expression", self.peek());
        }
        self.text.range("token", 1, 0);
        root
    }

    fn peek(&self) -> &str {
        if self.next < self.tokens.len() { &self.tokens[self.next].text } else { "" }
    }

    /// Consume the next token and show it consumed.
    fn take(&mut self) -> String {
        let token = &self.tokens[self.next];
        self.next += 1;
        self.text.range("token", token.start, token.end);
        for i in token.start..=token.end {
            self.text.mark(i, "done");
        }
        token.text.clone()
    }

    fn expect(&mut self, token: &str) {
        if self.peek() != token {
            panic!("expected {token}");
        }
        self.take();
    }

    fn node(&mut self, kind: &str, label: &str, value: i64, children: Vec<Node>) -> Node {
        let made = self.tree.create_labelled(value, label);
        self.kinds.insert(made.id(), kind.to_string());
        self.labels.insert(made.id(), label.to_string());
        if !children.is_empty() {
            self.tree.set_children(made, children);
        }
        made
    }

    /// Parse an expression whose operators all bind at least `min_power` tightly to their left.
    fn expression(&mut self, min_power: i64) -> Node {
        self.t.enter("expression", &[("min_power", min_power.into())]);
        let token = self.take();
        // The token that starts an expression: a number, a name, a prefix minus or an opening parenthesis.
        let mut left;
        if is_number(&token) {
            left = self.node("number", &token, token.parse().unwrap(), vec![]);
        } else if is_name(&token) {
            left = self.node("name", &token, 0, vec![]);
        } else if token == "-" {
            let power = self.powers.get(PREFIX, RIGHT);
            let negation = self.node("neg", "neg", 0, vec![]);
            let operand = self.expression(power);
            self.tree.set_children(negation, vec![operand]);
            left = negation;
        } else if token == "(" {
            left = self.expression(0);
            self.expect(")");
        } else {
            panic!("unexpected {token}");
        }
        // Operators that follow: each takes what is on its left if it binds tightly enough.
        while matches!(self.peek(), "+" | "-" | "*" | "^" | "(") {
            let op = self.peek().to_string();
            let row = match op.as_str() {
                "(" => CALL,
                "+" | "-" => ADD,
                "*" => MUL,
                _ => POW,
            };
            let power = self.powers.get(row, LEFT);
            if power < min_power {
                // The operator waiting in the caller binds more tightly: it takes `left`.
                self.t.note(format!(
                    "{op} binds with {power} < {min_power}: return, and the operator before takes the operand"
                ));
                break;
            }
            self.take();
            if op == "(" {
                let label = format!("{}()", self.labels[&left.id()]);
                let call = self.node("call", &label, 0, vec![left]);
                let mut arguments = vec![left];
                if self.peek() != ")" {
                    arguments.push(self.expression(0));
                    self.tree.set_children(call, arguments.clone());
                    while self.peek() == "," {
                        self.take();
                        arguments.push(self.expression(0));
                        self.tree.set_children(call, arguments.clone());
                    }
                }
                self.expect(")");
                left = call;
            } else {
                let right_power = self.powers.get(row, RIGHT);
                let binary = self.node("binary", &op, 0, vec![left]);
                let right = self.expression(right_power);
                self.tree.set_children(binary, vec![left, right]);
                left = binary;
            }
        }
        self.t.exit();
        left
    }
}

struct Instruction {
    op: String,
    argument: i64,
}

/// Append an instruction: its operation and, for push and calls, its argument.
fn emit(code: &mut TracedGrid, program: &mut Vec<Instruction>, op: &str, argument: i64) {
    let row = code.add_labelled_row(&program.len().to_string());
    code.set_text(row, 0, op);
    if op == "push" || op == "max" || op == "min" || op == "abs" {
        code.set(row, 1, argument);
    }
    program.push(Instruction { op: op.to_string(), argument });
}

/// Post-order: the code of the operands, then the instruction that combines them.
fn compile_tree(node: Node, parser: &Parser, code: &mut TracedGrid, program: &mut Vec<Instruction>) {
    let kind = parser.kinds[&node.id()].as_str();
    let children = parser.tree.children(node).to_vec();
    if kind == "number" {
        emit(code, program, "push", parser.tree.peek(node));
    } else if kind == "neg" {
        compile_tree(children[0], parser, code, program);
        emit(code, program, "neg", 0);
    } else if kind == "binary" {
        compile_tree(children[0], parser, code, program);
        compile_tree(children[1], parser, code, program);
        emit(code, program, opcode(&parser.labels[&node.id()]), 0);
    } else if kind == "call" {
        for &child in &children[1..] {
            compile_tree(child, parser, code, program);
        }
        parser.tree.mark(children[0], "path"); // the name of the function, compiled into the call instruction
        emit(code, program, &parser.labels[&children[0].id()], children.len() as i64 - 1);
    } else {
        panic!("{} is not called", parser.labels[&node.id()]);
    }
    parser.tree.mark(node, "path");
}

fn power(base: i64, exponent: i64) -> i64 {
    let mut result = 1;
    for _ in 0..exponent {
        result *= base;
    }
    result
}

/// Run the bytecode: every instruction takes its operands off the stack and pushes its result.
fn execute(code: &TracedGrid, program: &[Instruction], t: &Tracer) -> i64 {
    let mut stack = t.stack::<i64>("stack");
    for pc in 0..program.len() {
        if pc > 0 {
            code.mark(pc - 1, 0, "done");
        }
        code.mark(pc, 0, "active");
        let instruction = &program[pc];
        let op = instruction.op.as_str();
        if op == "push" {
            stack.push(instruction.argument);
        } else if op == "neg" {
            let value = stack.pop();
            stack.push(-value);
        } else if op == "max" || op == "min" || op == "abs" {
            let mut best = stack.pop();
            for _ in 0..instruction.argument - 1 {
                let value = stack.pop();
                if (op == "max" && value > best) || (op == "min" && value < best) {
                    best = value;
                }
            }
            if op == "abs" && best < 0 {
                best = -best;
            }
            stack.push(best);
        } else {
            let b = stack.pop(); // the right operand is on top
            let a = stack.pop();
            if op == "add" {
                stack.push(a + b);
            } else if op == "sub" {
                stack.push(a - b);
            } else if op == "mul" {
                stack.push(a * b);
            } else {
                stack.push(power(a, b));
            }
        }
    }
    code.mark(program.len() as i64 - 1, 0, "done");
    stack.pop()
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Read");
    t.legend("path", "Compiled");
    let mut powers = t.table("binding powers", &ROWS, &["left", "right"]);
    for row in 0..ROWS.len() {
        let (left, right) = POWERS[row];
        if row == PREFIX {
            powers.set_text(row, LEFT, "-");
        } else {
            powers.set(row, LEFT, left);
        }
        if row == CALL {
            powers.set_text(row, RIGHT, "-");
        } else {
            powers.set(row, RIGHT, right);
        }
    }
    let text = t.text("source", input["expression"].as_str());
    let mut parser = Parser::new(&text, &powers, t);
    let root = parser.parse();
    t.note("Compile the tree in post-order: operands first, then the operation that uses them");
    let mut code = t.table("bytecode", NO_LABELS, &["op", "arg"]);
    let mut program = Vec::new();
    compile_tree(root, &parser, &mut code, &mut program);
    let result = execute(&code, &program, t);
    t.set("result", result);
}
