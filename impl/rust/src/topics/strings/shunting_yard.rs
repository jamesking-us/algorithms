//! Shunting-yard: turn an infix expression into postfix with a stack of operators, then evaluate the postfix with a stack of values.

use algoviz::prelude::*;

/// How tightly each operator binds. "(" binds least of all, so nothing is ever popped past it.
fn precedence(symbol: char) -> i64 {
    match symbol {
        '(' => 0,
        '+' | '-' => 1,
        '*' => 2,
        _ => 3, // '^'
    }
}

const RIGHT_ASSOCIATIVE: char = '^'; // 2^3^2 is 2^(3^2); the others group to the left: 8-3-2 is (8-3)-2

/// A linked stack of operators. Each node shows its operator and holds its precedence.
struct OperatorStack {
    nodes: TracedNodes,
    top: Option<Node>,
    symbols: Vec<char>,    // the operators from bottom to top, untraced
    positions: Vec<usize>, // and where each stands in the expression
}

impl OperatorStack {
    fn new(t: &Tracer) -> OperatorStack {
        OperatorStack { nodes: t.nodes("operators", "list"), top: None, symbols: Vec::new(), positions: Vec::new() }
    }

    fn is_empty(&self) -> bool {
        self.top.is_none()
    }

    fn push(&mut self, symbol: char, position: usize) {
        let node = self.nodes.create_labelled(precedence(symbol), &symbol.to_string());
        if let Some(top) = self.top {
            self.nodes.set_next(node, top);
        }
        self.top = Some(node);
        self.nodes.pointer("top", node);
        self.symbols.push(symbol);
        self.positions.push(position);
    }

    /// Take the top operator off: its symbol and where it stands in the expression.
    fn pop(&mut self) -> (char, usize) {
        let node = self.top.unwrap();
        self.top = self.nodes.next(node);
        self.nodes.pointer("top", self.top);
        self.nodes.free(node);
        (self.symbols.pop().unwrap(), self.positions.pop().unwrap())
    }

    fn top_precedence(&self) -> i64 {
        self.nodes.value(self.top.unwrap())
    }
}

/// Move the top operator to the output.
fn pop_to_output(operators: &mut OperatorStack, output: &mut TracedText, expression: &TracedText) {
    let (symbol, position) = operators.pop();
    output.append(&symbol.to_string());
    expression.mark(position, "done");
}

/// Read the infix expression once, left to right. Numbers go straight to the output; operators wait on the stack.
///
/// An operator waits until one that binds less tightly arrives, so everything popped before
/// it binds at least as tightly and belongs in the output first.
fn to_postfix(expression: &TracedText, t: &Tracer) -> TracedText {
    let mut output = t.text("output", "");
    output.align(expression, 0);
    let mut operators = OperatorStack::new(t);

    for i in 0..expression.size() {
        expression.pointer("i", i);
        let token = expression.get(i);
        if token.is_ascii_digit() {
            output.append(&token.to_string());
            expression.mark(i, "done");
        } else if token == '(' {
            operators.push(token, i);
            expression.mark(i, "frontier");
        } else if token == ')' {
            while operators.top_precedence() != precedence('(') {
                pop_to_output(&mut operators, &mut output, expression);
            }
            let opening = operators.pop().1; // parentheses never reach the output
            expression.mark(opening, "rejected");
            expression.mark(i, "rejected");
        } else {
            let mine = precedence(token);
            while !operators.is_empty() {
                let above = operators.top_precedence();
                if above < mine || (above == mine && token == RIGHT_ASSOCIATIVE) {
                    break;
                }
                pop_to_output(&mut operators, &mut output, expression);
            }
            operators.push(token, i);
            expression.mark(i, "frontier");
        }
    }
    expression.pointer("i", -1);
    while !operators.is_empty() {
        pop_to_output(&mut operators, &mut output, expression);
    }
    output
}

fn apply(op: char, a: i64, b: i64) -> i64 {
    match op {
        '+' => a + b,
        '-' => a - b,
        '*' => a * b,
        _ => {
            let mut power = 1; // '^': b is never negative
            for _ in 0..b {
                power *= a;
            }
            power
        }
    }
}

/// Evaluate postfix with a stack of values: a number is pushed; an operator pops two and pushes the result.
fn evaluate(postfix: &TracedText, t: &Tracer) -> i64 {
    let mut values = t.stack::<i64>("values");
    for i in 0..postfix.size() {
        postfix.pointer("i", i);
        let token = postfix.get(i);
        if token.is_ascii_digit() {
            values.push(token as i64 - '0' as i64);
        } else {
            let b = values.pop(); // the right operand is on top
            let a = values.pop();
            values.push(apply(token, a, b));
        }
    }
    postfix.pointer("i", -1);
    values.pop()
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("frontier", "On the stack");
    t.legend("done", "In the output");
    t.legend("rejected", "Dropped");
    let expression = t.text("expression", input["expression"].as_str());
    t.note("Precedence: ^ binds tightest, then *, then + and -. Equal operators group to the left, except ^");
    let postfix = to_postfix(&expression, t);
    t.note("The postfix needs no parentheses and no precedence: evaluate it left to right with a stack of values");
    let result = evaluate(&postfix, t);
    t.set("result", result);
}
