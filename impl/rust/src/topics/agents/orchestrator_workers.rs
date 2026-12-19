//! Orchestrator and workers: a lead agent splits a task into subtasks and hands each to a worker. A
//! worker reads its material in a context of its own and sends back only a short summary, so the lead's
//! context grows by the summaries and not by the reading. Beside them, one agent that does all the
//! reading itself. Nothing here calls a model: the plan and every size, in tokens, come from the input.

use algoviz::prelude::*;

const LEAD: usize = 0; // node 0 of the graph and row 0 of the table; worker w is node w and row w
const TOKENS: usize = 0; // the only column of the table

struct Subtask {
    brief: i64,          // tokens in the lead's instructions to the worker
    documents: Vec<i64>, // tokens in each document the worker must read
    summary: i64,        // tokens in what the worker sends back
}

/// The context size of every agent, and whether it has outgrown the context window.
struct Contexts<'a> {
    table: &'a mut TracedGrid,
    window: i64,
    size: Vec<i64>,
}

impl<'a> Contexts<'a> {
    fn new(table: &'a mut TracedGrid, window: i64) -> Contexts<'a> {
        let rows = table.rows();
        Contexts { table, window, size: vec![0; rows] }
    }

    /// Add tokens to one agent's context.
    fn grow(&mut self, row: usize, tokens: i64) {
        self.size[row] += tokens;
        self.table.set(row, TOKENS, self.size[row]);
        if self.size[row] > self.window && self.size[row] - tokens <= self.window {
            self.table.mark(row, TOKENS, "rejected"); // it no longer fits in the window
        }
    }
}

/// The sizes the run is given, in tokens.
struct Sizes {
    task: i64,
    window: i64,
    overhead: i64,
    answer: i64,
}

/// Run the lead and its workers, and the solo agent beside them. Subtask w - 1 goes to worker w. Every
/// worker starts with `overhead` tokens of instructions. Return the final context sizes: the lead, each
/// worker, then the solo agent.
fn orchestrate(g: &TracedGraph, table: &mut TracedGrid, t: &Tracer, sizes: &Sizes, subtasks: &[Subtask]) -> Vec<i64> {
    let m = subtasks.len();
    let solo = m + 1; // the row of the agent that works alone
    let window = sizes.window;
    let mut contexts = Contexts::new(table, window);
    t.set("context window", window);
    g.mark_node(LEAD, "active");
    contexts.grow(LEAD, sizes.task);
    contexts.grow(solo, sizes.task);
    for w in 1..=m {
        let subtask = &subtasks[w - 1];
        contexts.grow(LEAD, subtask.brief); // what the lead writes stays in its own context
        g.label_edge(LEAD, w, &format!("brief {}", subtask.brief));
        g.mark_node(w, "active");
        contexts.grow(w, sizes.overhead + subtask.brief);
        for &document in &subtask.documents {
            contexts.grow(w, document); // the reading lands in the worker's context only
            contexts.grow(solo, document);
        }
        contexts.grow(w, subtask.summary);
        g.label_edge(LEAD, w, &format!("summary {}", subtask.summary));
        contexts.grow(LEAD, subtask.summary); // all the lead ever sees of the reading
        if contexts.size[w] > window {
            g.mark_node(w, "rejected");
            t.note(format!(
                "{} needs {} tokens, more than the window of {window}: this subtask is too big for one worker and \
                 should be split again",
                g.label(w),
                contexts.size[w]
            ));
        } else {
            g.mark_node(w, "done");
        }
    }
    contexts.grow(LEAD, sizes.answer);
    contexts.grow(solo, sizes.answer);
    g.mark_node(LEAD, if contexts.size[LEAD] > window { "rejected" } else { "done" });
    contexts.size
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("active", "Working");
    t.legend("done", "Finished");
    t.legend("rejected", "Over the window");
    let g = t.graph("team", &input["graph"]);
    let mut rows: Vec<String> = (0..g.size()).map(|v| g.label(v).to_string()).collect();
    rows.push("solo agent".to_string());
    let mut table = t.table("context", &rows, &["tokens"]);
    let subtasks: Vec<Subtask> = input["subtasks"]
        .as_array()
        .iter()
        .map(|subtask| Subtask {
            brief: subtask["brief"].as_i64(),
            documents: subtask["documents"].as_i64_vec(),
            summary: subtask["summary"].as_i64(),
        })
        .collect();
    let window = input["window"].as_i64();
    let given = Sizes {
        task: input["task"].as_i64(),
        window,
        overhead: input["overhead"].as_i64(),
        answer: input["answer"].as_i64(),
    };
    let sizes = orchestrate(&g, &mut table, t, &given, &subtasks);
    let lead = sizes[LEAD];
    let solo = sizes[sizes.len() - 1];
    let mut total = 0;
    for &size in &sizes[..sizes.len() - 1] {
        total += size;
    }
    let verdict = if lead > window {
        format!("both are over the window of {window}")
    } else if solo > window {
        format!("only the lead fits the window of {window}")
    } else {
        format!("both fit the window of {window}")
    };
    t.note(format!(
        "The lead ends with {lead} tokens in its context, and one agent doing all the reading itself with {solo}: \
         {verdict}"
    ));
    t.note(format!(
        "Isolation is not free: the lead and its workers held {total} tokens between them, the solo agent {solo}"
    ));
}
