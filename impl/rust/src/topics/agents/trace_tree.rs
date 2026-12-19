//! Traces and spans: a trace arrives as a flat list of span records, each naming its parent. Link the
//! records into a tree, then walk it bottom-up: a span's time is its end minus its start, its self time is
//! what is left once the stretches covered by its children are taken out, and its tokens add up over its
//! subtree. The slowest path follows the longest child down from the root.

use algoviz::prelude::*;
use std::collections::HashMap;

const START: usize = 0; // the columns of the table
const END: usize = 1;
const TIME: usize = 2;
const SELF: usize = 3;
const TOKENS: usize = 4;
const ALL_TOKENS: usize = 5;

struct Span {
    id: i64,
    parent_id: i64, // 0 for a root
    name: String,
    start: i64,
    end: i64,
    tokens: i64,
    row: usize,           // its row of the table
    view: Node,           // its node on screen
    children: Vec<usize>, // positions in the list of spans
    orphan: bool,         // true if its parent is not in the trace
    time: i64,
    self_time: i64,
    all_tokens: i64,
}

/// Insertion sort by start time; spans that start together stay in input order.
fn by_start(children: &mut [usize], spans: &[Span]) {
    for i in 1..children.len() {
        let span = children[i];
        let mut j = i;
        while j > 0 && spans[children[j - 1]].start > spans[span].start {
            children[j] = children[j - 1];
            j -= 1;
        }
        children[j] = span;
    }
}

/// Make a span of each record and hang it under its parent. Return the roots, in input order: the
/// spans with no parent, and the orphans whose parent is not in the trace.
fn assemble(
    records: &Json,
    spans: &mut Vec<Span>,
    nodes: &mut TracedNodes,
    table: &mut TracedGrid,
    t: &Tracer,
) -> Vec<usize> {
    let mut by_id: HashMap<i64, usize> = HashMap::new();
    for (row, record) in records.as_array().iter().enumerate() {
        let id = record["id"].as_i64();
        let name = record["name"].as_str().to_string();
        let view = nodes.create_labelled(id, &name);
        let span = Span {
            id,
            parent_id: record["parent"].as_i64(),
            name,
            start: record["start"].as_i64(),
            end: record["end"].as_i64(),
            tokens: record["tokens"].as_i64(),
            row,
            view,
            children: Vec::new(),
            orphan: false,
            time: 0,
            self_time: 0,
            all_tokens: 0,
        };
        table.set(row, START, span.start);
        table.set(row, END, span.end);
        table.set(row, TOKENS, span.tokens);
        by_id.insert(span.id, row);
        spans.push(span);
    }
    let mut roots = Vec::new();
    for i in 0..spans.len() {
        let parent_id = spans[i].parent_id;
        if parent_id == 0 {
            roots.push(i);
        } else if let Some(&parent) = by_id.get(&parent_id) {
            spans[parent].children.push(i);
        } else {
            let span = &mut spans[i];
            span.orphan = true;
            nodes.mark(span.view, "rejected");
            t.note(format!(
                "Span {} ({}) names parent {parent_id}, which is not in the trace: it is an orphan, kept as a root of \
                 its own",
                span.id, span.name
            ));
            roots.push(i);
        }
    }
    for i in 0..spans.len() {
        if !spans[i].children.is_empty() {
            let mut children = std::mem::take(&mut spans[i].children);
            by_start(&mut children, spans);
            let views: Vec<Node> = children.iter().map(|&child| spans[child].view).collect();
            nodes.set_children(spans[i].view, views);
            spans[i].children = children;
        }
    }
    roots
}

/// Post-order: finish the children, then fill in this span's time, self time and subtree tokens.
fn measure(at: usize, spans: &mut [Span], nodes: &TracedNodes, table: &mut TracedGrid) {
    nodes.mark(spans[at].view, "active");
    spans[at].all_tokens = spans[at].tokens;
    let mut covered = 0; // how much of this span its children cover; they may overlap each other
    let mut reached = spans[at].start; // the children cover everything up to here, as far as they have been counted
    let children = spans[at].children.clone();
    for index in children {
        measure(index, spans, nodes, table);
        let (child_tokens, child_start, child_end) = (spans[index].all_tokens, spans[index].start, spans[index].end);
        spans[at].all_tokens += child_tokens;
        let begin = child_start.max(reached);
        let finish = child_end.min(spans[at].end);
        if finish > begin {
            covered += finish - begin;
            reached = finish;
        }
    }
    let span = &mut spans[at];
    span.time = span.end - span.start;
    span.self_time = span.time - covered;
    table.set(span.row, TIME, span.time);
    table.set(span.row, SELF, span.self_time);
    table.set(span.row, ALL_TOKENS, span.all_tokens);
    nodes.note(span.view, format!("{} ms", span.time));
    nodes.mark(span.view, if span.orphan { "rejected" } else { "visited" });
}

/// From the root, step into the longest child, until a span spends more time in itself than in any
/// one child. Return the spans on the path.
fn slowest_path(root: usize, spans: &[Span], nodes: &TracedNodes, table: &TracedGrid) -> Vec<usize> {
    let mut path = Vec::new();
    let mut at = root;
    loop {
        let span = &spans[at];
        path.push(at);
        nodes.mark(span.view, "path");
        let mut longest: Option<usize> = None;
        for &child in &span.children {
            if longest.is_none_or(|l| spans[child].time > spans[l].time) {
                longest = Some(child);
            }
        }
        match longest {
            Some(l) if spans[l].time >= span.self_time => at = l,
            _ => {
                table.mark(span.row, SELF, "path");
                return path;
            }
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("rejected", "Orphan");
    t.legend("path", "Slowest path");
    let records = &input["spans"];
    let mut nodes = t.nodes("trace", "tree");
    let rows: Vec<String> = records
        .as_array()
        .iter()
        .map(|record| format!("{} {}", record["id"].as_i64(), record["name"].as_str()))
        .collect();
    let mut table = t.table("spans", &rows, &["start", "end", "time", "self time", "tokens", "all tokens"]);
    let mut spans = Vec::new();
    let roots = assemble(records, &mut spans, &mut nodes, &mut table, t);
    if roots.is_empty() {
        t.note("No span is a root: the parent links run in a circle");
        return;
    }
    for &root in &roots {
        measure(root, &mut spans, &nodes, &mut table);
    }
    let main = &spans[roots[0]];
    let path = slowest_path(roots[0], &spans, &nodes, &table);
    let last = &spans[path[path.len() - 1]];
    t.note(format!(
        "The run took {} ms and {} tokens. The slowest path ends at span {} ({}), with {} ms of its own",
        main.time, main.all_tokens, last.id, last.name, last.self_time
    ));
}
