//! Constrained decoding: before every choice, a state machine for the wanted format masks the tokens that would break it, so the output always parses.

use algoviz::prelude::*;

const END: &str = "<end>"; // the token that stops decoding

type Tokens = Vec<String>;

/// Does the token belong to the kind an arrow asks for? A kind is "string", "number" or one exact token.
fn fits(kind: &str, token: &str) -> bool {
    let first = token.as_bytes()[0];
    if kind == "string" {
        return first == b'"';
    }
    if kind == "number" {
        return first == b'-' || first.is_ascii_digit();
    }
    token == kind
}

/// A finite automaton for one output format. Each arrow accepts one kind of token; state 0 is the start.
struct Machine {
    graph: TracedGraph,
    accept: usize,
    arrows: Vec<Vec<(usize, String)>>, // (target, kind) by state
}

impl Machine {
    fn new(graph: TracedGraph, kinds: &Tokens, accept: usize) -> Machine {
        let mut arrows = vec![Vec::new(); graph.size()];
        for (e, edge) in graph.edges().iter().enumerate() {
            arrows[edge.u].push((edge.v, kinds[e].clone()));
            graph.label_edge(edge.u, edge.v, &kinds[e]);
        }
        Machine { graph, accept, arrows }
    }

    /// The state reached by reading `token` in `state`, or none if no arrow accepts it.
    fn step(&self, state: usize, token: &str) -> Option<usize> {
        for (target, kind) in &self.arrows[state] {
            if fits(kind, token) {
                return Some(*target);
            }
        }
        None
    }
}

/// The allowed token with the highest score in this step's row; the earliest of several equal. None if none.
fn highest(scores: &TracedGrid, step: usize, allowed: &[bool]) -> Option<usize> {
    let mut best: Option<usize> = None;
    for c in 0..scores.cols() {
        if allowed[c] && best.is_none_or(|b| scores.real_value(step, c) > scores.real_value(step, b)) {
            best = Some(c);
        }
    }
    best
}

/// Take the top-scoring token at every step, whatever it is, until END or the last step.
fn decode_freely(scores: &TracedGrid, tokens: &Tokens, output: &mut TracedSymbolStack) -> Tokens {
    let mut chosen = Vec::new();
    let everything = vec![true; tokens.len()];
    for step in 0..scores.rows() {
        let best = highest(scores, step, &everything).unwrap();
        scores.mark(step, best, "pivot");
        output.push(&tokens[best]);
        if tokens[best] == END {
            break;
        }
        chosen.push(tokens[best].clone());
    }
    chosen
}

/// Run the machine over finished text: it parses if every token has an arrow and the walk ends in the accepting state.
fn parses(machine: &Machine, text: &Tokens, t: &Tracer) -> bool {
    let graph = &machine.graph;
    let length = text.len();
    let mut state = 0;
    for i in 0..=length {
        let token = if i < length { text[i].as_str() } else { END };
        let Some(target) = machine.step(state, token) else {
            graph.mark_node(state, "rejected");
            if i < length {
                t.note(format!(
                    "Token {} is {}, which no arrow out of state {} accepts: the text does not parse",
                    i + 1,
                    token,
                    graph.label(state)
                ));
            } else {
                t.note(format!(
                    "The text stops in state {}, before the format is complete: it does not parse",
                    graph.label(state)
                ));
            }
            return false;
        };
        graph.mark_node(state, "visited");
        state = target;
    }
    if state != machine.accept {
        graph.mark_node(state, "rejected");
        t.note(format!(
            "The text stops in state {}, before the format is complete: it does not parse",
            graph.label(state)
        ));
        return false;
    }
    graph.mark_node(state, "done");
    true
}

/// At every step mask the tokens the machine has no arrow for, then take the top-scoring token that is left.
///
/// Returns the text, or nothing if the steps ran out before the accepting state was reached.
fn decode_constrained(
    scores: &TracedGrid,
    tokens: &Tokens,
    machine: &Machine,
    output: &mut TracedSymbolStack,
    t: &Tracer,
) -> Option<Tokens> {
    let graph = &machine.graph;
    let mut chosen = Vec::new();
    let mut state = 0;
    graph.mark_node(state, "active");
    for step in 0..scores.rows() {
        let mut allowed = Vec::new();
        for token in tokens {
            allowed.push(machine.step(state, token).is_some());
        }
        for (c, &ok) in allowed.iter().enumerate() {
            if !ok {
                scores.mark(step, c, "rejected");
            }
        }
        let Some(best) = highest(scores, step, &allowed) else {
            t.note(format!("No token in the vocabulary fits state {}: decoding is stuck", graph.label(state)));
            return None;
        };
        scores.mark(step, best, "path");
        output.push(&tokens[best]);
        let target = machine.step(state, &tokens[best]).unwrap();
        graph.mark_edge(state, target, "path");
        if target != state {
            graph.mark_node(state, "visited");
        }
        if tokens[best] != END {
            chosen.push(tokens[best].clone());
        }
        state = target;
        if state == machine.accept {
            graph.mark_node(state, "done");
            return Some(chosen);
        }
        graph.mark_node(state, "active");
    }
    t.note(format!("The steps ran out in state {}: a mask cannot finish a text that is cut short", graph.label(state)));
    None
}

/// The tokens written one after another, as the text they make.
fn joined(tokens: &Tokens) -> String {
    tokens.concat()
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("pivot", "Unconstrained choice");
    t.legend("rejected", "Not allowed here");
    t.legend("path", "Constrained choice");
    t.legend("active", "Current state");
    t.legend("visited", "State passed");
    t.legend("done", "Accepted");
    let scores = t.grid("scores", &input["scores"]);
    let tokens = input["scores"]["col_labels"].as_string_vec();
    let kinds = input["kinds"].as_string_vec();
    let machine = Machine::new(t.graph("machine", &input["machine"]), &kinds, input["accept"].as_usize());

    let mut free_output = t.symbol_stack("unconstrained output");
    let text = decode_freely(&scores, &tokens, &mut free_output);
    if parses(&machine, &text, t) {
        t.note(format!("The unconstrained text {} happens to parse: nothing guaranteed it", joined(&text)));
    }

    let mut masked_output = t.symbol_stack("constrained output");
    let masked = decode_constrained(&scores, &tokens, &machine, &mut masked_output, t);
    if let Some(masked) = masked {
        t.note(format!(
            "The constrained text {} parses: every token followed an arrow of the machine",
            joined(&masked)
        ));
    }
}
