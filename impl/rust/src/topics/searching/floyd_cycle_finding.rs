//! Floyd's cycle finding: a tortoise and a hare on a linked list that may loop back on itself.

use algoviz::prelude::*;

/// Return the first node of the cycle and the cycle's length, or (None, 0) if the list ends.
fn find_cycle(nodes: &TracedNodes, t: &Tracer, head: Option<Node>) -> (Option<Node>, i64) {
    // Phase 1: the hare takes two steps for every one the tortoise takes.
    let mut tortoise = head;
    let mut hare = head;
    nodes.pointer("tortoise", tortoise);
    nodes.pointer("hare", hare);
    let mut steps = 0;
    let mut met = false;
    while let Some(h) = hare {
        let Some(h1) = nodes.next(h) else { break };
        tortoise = nodes.next(tortoise.unwrap());
        hare = nodes.next(h1);
        steps += 1;
        t.set("steps", steps);
        nodes.pointer("tortoise", tortoise);
        nodes.pointer("hare", hare);
        if tortoise == hare {
            met = true;
            break;
        }
    }
    if !met {
        t.note("The hare reached the end of the list: there is no cycle");
        return (None, 0);
    }
    let mut hare = hare.unwrap();
    nodes.mark(hare, "pivot");
    t.note("They meet inside the cycle");

    // Phase 2: from the head and from the meeting point, at the same speed, they meet at the start.
    let mut tortoise = head.unwrap();
    nodes.pointer("tortoise", tortoise);
    while tortoise != hare {
        tortoise = nodes.next(tortoise).unwrap();
        hare = nodes.next(hare).unwrap();
        nodes.pointer("tortoise", tortoise);
        nodes.pointer("hare", hare);
    }
    let start = tortoise;
    nodes.mark(start, "target");
    nodes.drop("tortoise");

    // Phase 3: walk once round the cycle to measure it.
    let mut length = 1;
    t.set("length", length);
    hare = nodes.next(start).unwrap();
    nodes.pointer("hare", hare);
    while hare != start {
        nodes.mark(hare, "path");
        length += 1;
        t.set("length", length);
        hare = nodes.next(hare).unwrap();
        nodes.pointer("hare", hare);
    }
    nodes.drop("hare");
    (Some(start), length)
}

/// Link the values into a list; the last node links back to node cycle_start, if it is not -1.
fn build(nodes: &mut TracedNodes, values: &[i64], cycle_start: i64) -> Option<Node> {
    let mut created: Vec<Node> = Vec::new();
    for &value in values {
        created.push(nodes.create(value));
    }
    for i in 0..created.len().saturating_sub(1) {
        nodes.set_next(created[i], created[i + 1]);
    }
    if created.is_empty() {
        return None;
    }
    nodes.pointer("head", created[0]);
    if cycle_start >= 0 {
        nodes.set_next(*created.last().unwrap(), created[cycle_start as usize]);
    }
    Some(created[0])
}

pub fn run(input: &Json, t: &Tracer) {
    let mut nodes = t.nodes("list", "list");
    let head = build(&mut nodes, &input["values"].as_i64_vec(), input["cycle_start"].as_i64());
    find_cycle(&nodes, t, head);
}
