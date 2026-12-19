//! Lethal trifecta check: a monitor watches the tool calls of a session and keeps three flags for every
//! context (an agent's working memory): it holds private data, it holds untrusted content, it has sent data
//! out. Taint flows with the data: a tool's result taints the context it lands in, and a reply carries the
//! sender's taint to the receiver. A call that would give one context all three flags is blocked.

use algoviz::prelude::*;

const PRIVATE: usize = 1; // the three flags, as bits
const UNTRUSTED: usize = 2;
const EXTERNAL: usize = 4;
const ALL: usize = PRIVATE | UNTRUSTED | EXTERNAL;
const TAINT_STATE: [&str; 4] = ["visited", "target", "frontier", "pivot"]; // taint 0, private, untrusted, both
const FLAG_STATE: [&str; 3] = ["target", "frontier", "tree"]; // how to mark each column of the table

struct Context {
    name: String,
    tools: Vec<String>,
}

struct Step {
    by: usize,
    to: usize,
    tool: String,
    reply: bool,
    gives: usize, // the flag the tool's label stands for; 0 for a reply or a tool with no label
}

fn bit(label: &str) -> usize {
    match label {
        "private" => PRIVATE,
        "untrusted" => UNTRUSTED,
        "external" => EXTERNAL,
        _ => 0,
    }
}

/// The data-flow picture: one node per context along the bottom, one per step along the top. A send
/// draws data out of its caller's context, a read delivers its result into a context, a reply does both.
fn session_graph(contexts: &[Context], steps: &[Step]) -> Json {
    let mut nodes = Vec::new();
    let mut edges = Vec::new();
    let count = contexts.len();
    for (j, context) in contexts.iter().enumerate() {
        nodes.push(Json::object(vec![
            ("label", Json::from(context.name.as_str())),
            ("x", Json::from((j + 1) as f64 / (count + 1) as f64)),
            ("y", Json::from(0.8)),
        ]));
    }
    for (i, step) in steps.iter().enumerate() {
        let node = count + i;
        nodes.push(Json::object(vec![
            ("label", Json::from(format!("{} {}", i + 1, step.tool))),
            ("x", Json::from((i + 1) as f64 / (steps.len() + 1) as f64)),
            ("y", Json::from(0.2)),
        ]));
        if step.reply || step.gives == EXTERNAL {
            edges.push(Json::from(vec![step.by, node]));
        }
        if step.reply || step.gives != EXTERNAL {
            edges.push(Json::from(vec![node, step.to]));
        }
    }
    Json::object(vec![("directed", Json::from(true)), ("nodes", Json::Array(nodes)), ("edges", Json::Array(edges))])
}

/// The flags in words, for a note.
fn describe(flags: usize) -> String {
    let mut words = String::new();
    if flags & PRIVATE != 0 {
        words += "private data";
    }
    if flags & UNTRUSTED != 0 {
        words += if words.is_empty() { "" } else { " and " };
        words += "untrusted content";
    }
    if flags & EXTERNAL != 0 {
        words += if words.is_empty() { "" } else { " and " };
        words += "a way out";
    }
    if words.is_empty() { "nothing".to_string() } else { words }
}

/// Check every step in turn. Return the verdict on each ("allowed", "blocked" or "refused") and the
/// flags each context ends with.
fn monitor(
    contexts: &[Context],
    steps: &[Step],
    graph: &TracedGraph,
    table: &mut TracedGrid,
    t: &Tracer,
) -> (Vec<&'static str>, Vec<usize>) {
    let mut flags = vec![0; contexts.len()];
    let mut verdicts = Vec::new();
    let mut warned = false; // the first untrusted content to arrive gets a note
    for (i, step) in steps.iter().enumerate() {
        let by = step.by;
        let to = step.to;
        let caller = &contexts[by];
        let to_name = &contexts[to].name;
        let node = contexts.len() + i;
        let number = (i + 1).to_string();
        if step.reply {
            t.set("step", format!("{number}: {} replies to {to_name}", caller.name));
        } else if to != by {
            t.set("step", format!("{number}: {} calls {}, result to {to_name}", caller.name, step.tool));
        } else {
            t.set("step", format!("{number}: {} calls {}", caller.name, step.tool));
        }
        graph.mark_node(node, "active");
        if !step.reply && !caller.tools.contains(&step.tool) {
            graph.mark_node(node, "rejected");
            t.note(format!("Step {number}: {} has no tool named {}, so the call is refused", caller.name, step.tool));
            verdicts.push("refused");
            continue;
        }
        // What the step would add: to the caller's flags, and to the flags of the context it delivers to.
        let sends = !step.reply && step.gives == EXTERNAL;
        let to_caller = if sends { EXTERNAL } else { 0 };
        let delivered = if step.reply {
            flags[by] & (PRIVATE | UNTRUSTED) // a reply can carry anything its sender holds
        } else if sends {
            0
        } else {
            step.gives
        };
        if sends || step.reply {
            graph.inspect(by, node);
        }
        if !sends {
            graph.inspect(node, to);
        }
        let after_by = flags[by] | to_caller | (if to == by { delivered } else { 0 });
        let after_to = flags[to] | delivered | (if to == by { to_caller } else { 0 });
        if after_by == ALL || after_to == ALL {
            let victim = if after_by == ALL { by } else { to };
            let held = flags[victim];
            graph.mark_node(node, "rejected");
            t.note(format!(
                "Step {number} is blocked: {} already holds {}, and this would add {}: all three",
                contexts[victim].name,
                describe(held),
                describe(ALL & !held)
            ));
            verdicts.push("blocked");
            continue;
        }
        if sends || step.reply {
            graph.mark_edge(by, node, TAINT_STATE[flags[by] & (PRIVATE | UNTRUSTED)]);
        }
        if !sends {
            graph.mark_edge(node, to, TAINT_STATE[delivered]);
        }
        let changes = [(by, after_by), (to, after_to)];
        for (context, after) in changes {
            let gained = after & !flags[context];
            for (column, state) in FLAG_STATE.iter().enumerate() {
                if gained & (1 << column) != 0 {
                    table.set_text(context, column, "yes");
                    table.mark(context, column, state);
                }
            }
            if gained & (PRIVATE | UNTRUSTED) != 0 {
                graph.mark_node(context, TAINT_STATE[after & (PRIVATE | UNTRUSTED)]);
            }
            if gained & UNTRUSTED != 0 && !warned {
                warned = true;
                t.note(format!(
                    "{} now holds untrusted content: whatever it does next may be steered by instructions hidden in \
                     that content",
                    contexts[context].name
                ));
            }
            flags[context] = after;
        }
        graph.mark_node(node, "done");
        verdicts.push("allowed");
    }
    (verdicts, flags)
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("done", "Allowed");
    t.legend("rejected", "Blocked");
    t.legend("target", "Private data");
    t.legend("frontier", "Untrusted content");
    t.legend("pivot", "Private and untrusted");
    t.legend("tree", "Sends out");
    t.legend("visited", "No taint");
    let mut contexts = Vec::new();
    let mut names = Vec::new();
    for context in input["contexts"].as_array() {
        let made = Context { name: context["name"].as_str().to_string(), tools: context["tools"].as_string_vec() };
        names.push(made.name.clone());
        contexts.push(made);
    }
    let mut steps = Vec::new();
    for step in input["steps"].as_array() {
        let tool = step["tool"].as_str();
        let mut gives = 0;
        for known in input["tools"].as_array() {
            if known["name"].as_str() == tool {
                gives = bit(known["gives"].as_str());
            }
        }
        let by = names.iter().position(|name| name == step["by"].as_str()).expect("no such context");
        let to = names.iter().position(|name| name == step["to"].as_str()).expect("no such context");
        steps.push(Step { by, to, tool: tool.to_string(), reply: tool == "reply", gives });
    }
    let graph = t.graph("data flow", &session_graph(&contexts, &steps));
    let mut table = t.table("flags", &names, &["private data", "untrusted content", "sends out"]);
    let verdicts = monitor(&contexts, &steps, &graph, &mut table, t).0;
    let stopped = verdicts.len() - verdicts.iter().filter(|&&v| v == "allowed").count();
    if stopped == 0 {
        t.note("Every step was allowed: no context ever held all three");
    } else {
        t.note(format!("Steps stopped: {stopped} of {}. No context ever held all three", verdicts.len()));
    }
}
