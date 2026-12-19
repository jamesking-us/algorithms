//! Reverse-mode automatic differentiation: one forward pass for the values, one backward pass for every derivative.
//!
//! An expression is a graph: inputs, and operations whose operands are earlier nodes. The forward pass fills in
//! each node's value in order. The backward pass starts with gradient 1 at the output and walks the nodes in
//! reverse; each node hands its gradient to its operands, multiplied by the local slope of its own operation.
//! A node used twice receives two contributions, and they add.

use algoviz::prelude::*;

type Operands = Vec<Vec<usize>>;

/// Each node's operands: the nodes with an edge into it, in input order.
fn operand_lists(graph: &TracedGraph) -> Operands {
    let mut operands = vec![Vec::new(); graph.size()];
    for edge in graph.edges() {
        operands[edge.v].push(edge.u);
    }
    operands
}

/// The value of one operation.
fn evaluate(op: &str, args: &[f64]) -> f64 {
    if op == "add" {
        let mut total = 0.0;
        for &a in args {
            total += a;
        }
        return total;
    }
    if op == "mul" {
        let mut product = 1.0;
        for &a in args {
            product *= a;
        }
        return product;
    }
    if op == "tanh" {
        return fmath::tanh(args[0]);
    }
    fmath::exp(args[0])
}

/// How fast one operation's result changes with its k-th operand, the others held still.
fn local_slope(op: &str, args: &[f64], value: f64, k: usize) -> f64 {
    if op == "add" {
        return 1.0;
    }
    if op == "mul" {
        let mut product = 1.0; // the product of all the other operands
        for (j, &a) in args.iter().enumerate() {
            if j != k {
                product *= a;
            }
        }
        return product;
    }
    if op == "tanh" {
        return 1.0 - value * value;
    }
    value // exp is its own slope
}

/// The node as a formula, such as "q = x + y".
fn describe(graph: &TracedGraph, op: &str, node: usize, operands: &[usize]) -> String {
    let mut text = format!("{} = ", graph.label(node));
    if op == "add" || op == "mul" {
        for (k, &u) in operands.iter().enumerate() {
            if k > 0 {
                text += if op == "add" { " + " } else { " * " };
            }
            text += graph.label(u);
        }
        return text;
    }
    format!("{text}{op}({})", graph.label(operands[0]))
}

fn gather(values: &[f64], operands: &[usize]) -> Vec<f64> {
    operands.iter().map(|&u| values[u]).collect()
}

/// Fill in every node's value. The nodes are listed in an order in which operands come first.
fn forward(graph: &TracedGraph, ops: &[String], operands: &Operands, inputs: &[f64], t: &Tracer) -> Vec<f64> {
    let mut values = vec![0.0; graph.size()];
    let mut next_input = 0;
    for node in 0..graph.size() {
        graph.mark_node(node, "active");
        if ops[node] == "input" {
            values[node] = inputs[next_input];
            next_input += 1;
        } else {
            t.note(describe(graph, &ops[node], node, &operands[node]));
            for &u in &operands[node] {
                graph.inspect(u, node);
            }
            values[node] = evaluate(&ops[node], &gather(&values, &operands[node]));
        }
        graph.set_value(node, values[node]);
        graph.mark_node(node, "done");
    }
    values
}

/// A number with at most three decimals, written out by hand so every language prints the same text.
fn brief(x: f64) -> String {
    let scaled = ((if x >= 0.0 { x } else { -x }) * 1000.0 + 0.5) as i64;
    if scaled == 0 {
        return "0".to_string();
    }
    let mut text = (scaled / 1000).to_string();
    let fraction = scaled % 1000;
    if fraction > 0 {
        let digits = (1000 + fraction).to_string();
        text += ".";
        text += digits[1..].trim_end_matches('0');
    }
    if x < 0.0 { format!("-{text}") } else { text }
}

/// The derivative of the last node with respect to every node, in one sweep from the output back.
fn backward(graph: &TracedGraph, ops: &[String], operands: &Operands, values: &[f64]) -> Vec<f64> {
    let size = graph.size();
    let mut gradients = vec![0.0; size];
    let mut reached = vec![false; size];
    let output = size - 1;
    gradients[output] = 1.0; // the output changes one for one with itself
    reached[output] = true;
    graph.set_value(output, 1.0);
    for node in (0..=output).rev() {
        // Every node that uses this one has already been handled, so its gradient is complete.
        graph.mark_node(node, "active");
        if !reached[node] {
            graph.set_value(node, 0.0); // the output does not depend on this node at all
        }
        let args = gather(values, &operands[node]);
        for (k, &u) in operands[node].iter().enumerate() {
            let slope = local_slope(&ops[node], &args, values[node], k);
            graph.label_edge(u, node, &brief(slope));
            gradients[u] += gradients[node] * slope;
            graph.set_value(u, gradients[u]);
            if !reached[u] {
                graph.mark_node(u, "frontier");
                reached[u] = true;
            }
        }
        graph.mark_node(node, "done");
    }
    gradients
}

pub fn run(input: &Json, t: &Tracer) {
    let ops = input["ops"].as_string_vec();
    let inputs = input["inputs"].as_f64_vec();
    t.legend("frontier", "Gradient still collecting");
    let value_graph = t.graph("values", &input["graph"]);
    let operands = operand_lists(&value_graph);
    let values = forward(&value_graph, &ops, &operands, &inputs, t);
    t.set("output", values[values.len() - 1]);

    t.note(
        "Backward pass: the output's gradient is 1; each node passes its gradient back, times the slope on the edge",
    );
    let gradient_graph = t.graph("gradients", &input["graph"]);
    let gradients = backward(&gradient_graph, &ops, &operands, &values);
    let output = gradient_graph.size() - 1;
    for node in 0..gradient_graph.size() {
        if ops[node] == "input" {
            t.set(format!("d{}/d{}", gradient_graph.label(output), gradient_graph.label(node)), gradients[node]);
        }
    }
}
