//! Tool search: an agent with a large catalogue of tools can put every tool definition in the
//! context up front, or keep only a small search tool there, search the catalogue with the words of
//! the task, and load the definitions of the best matches alone.
//!
//! No language model runs here. The task's own wording is used as the search query, where a real
//! agent would write the query itself, and each task names the tool it needs so the result can be
//! checked. The token counts are illustrative.

use algoviz::prelude::*;

struct Tool {
    name: String,
    description: String,
    tokens: i64,
}

struct Task {
    query: String,
    needs: String,
}

#[derive(Default)]
#[allow(dead_code)]
struct Totals {
    up_front: i64, // context tokens spent on tool definitions with every tool loaded
    search: i64,   // the same with tool search
    served: i64,   // tasks that got the tool they need
}

fn contains(words: &[String], word: &str) -> bool {
    words.iter().any(|w| w == word)
}

/// The distinct words of a text in order of first appearance, without the ignored ones.
fn terms(text: &str, ignore: &[String]) -> Vec<String> {
    let mut found: Vec<String> = Vec::new();
    for word in text.split([' ', '_']) {
        if !word.is_empty() && !contains(ignore, word) && !contains(&found, word) {
            found.push(word.to_string());
        }
    }
    found
}

/// The query's words that also appear in the tool's name or description.
fn shared_terms(query: &[String], tool: &[String]) -> Vec<String> {
    query.iter().filter(|word| contains(tool, word)).cloned().collect()
}

/// The `top_k` tools with the highest scores above zero, earlier tool first among equals.
fn best_matches(scores: &[i64], top_k: usize) -> Vec<usize> {
    let mut order: Vec<usize> = Vec::new();
    for tool in 0..scores.len() {
        let mut at = order.len();
        while at > 0 && scores[order[at - 1]] < scores[tool] {
            at -= 1;
        }
        order.insert(at, tool);
    }
    order.iter().take(top_k).copied().filter(|&tool| scores[tool] > 0).collect()
}

/// Serve every task both ways.
fn compare(tools: &[Tool], tasks: &[Task], ignore: &[String], top_k: usize, search_tool: i64, t: &Tracer) -> Totals {
    let names: Vec<String> = tools.iter().map(|tool| tool.name.clone()).collect();
    let numbers: Vec<String> = (0..tasks.len()).map(|k| format!("task {}", k + 1)).collect();
    let mut columns = vec!["tokens".to_string()];
    columns.extend(numbers.iter().cloned());
    let mut catalogue = t.table("catalogue", &names, &columns);
    let mut spent = t.table("context tokens", &["all tools up front", "tool search"], &numbers);
    let chart = t.plot("tokens per task", &["all tools up front", "tool search"], "task", "context tokens");
    let mut up_front = 0;
    for (k, tool) in tools.iter().enumerate() {
        catalogue.set(k, 0, tool.tokens);
        up_front += tool.tokens;
    }
    t.set("all definitions", up_front);

    let mut totals = Totals::default();
    for (c, task) in tasks.iter().enumerate() {
        t.set("task", task.query.as_str());
        let query = terms(&task.query, ignore);
        let mut scores = Vec::new();
        for (k, tool) in tools.iter().enumerate() {
            t.set("tool", format!("{}: {}", tool.name, tool.description));
            let shared = shared_terms(&query, &terms(&format!("{} {}", tool.name, tool.description), ignore));
            let words = if shared.is_empty() { "none".to_string() } else { shared.join(" ") };
            t.set("shared words", words);
            let score = shared.len() as i64;
            scores.push(score);
            catalogue.set(k, c + 1, score);
        }

        let loaded = best_matches(&scores, top_k);
        let needed = names.iter().position(|name| *name == task.needs).expect("no such tool");
        let mut cost = search_tool;
        for &k in &loaded {
            cost += tools[k].tokens;
            catalogue.mark(k, c + 1, if k == needed { "target" } else { "done" });
        }
        if loaded.contains(&needed) {
            totals.served += 1;
        } else {
            catalogue.mark(needed, c + 1, "rejected");
            if !loaded.is_empty() {
                t.note(format!(
                    "Task {} needs {}, but other tools share more words with the task: the wrong definitions are loaded",
                    c + 1,
                    task.needs
                ));
            } else {
                t.note(format!(
                    "Task {} needs {}, but its description shares no word with the task: nothing is loaded",
                    c + 1,
                    task.needs
                ));
            }
        }
        spent.set(0, c, up_front);
        spent.set(1, c, cost);
        chart.add("all tools up front", c + 1, up_front);
        chart.add("tool search", c + 1, cost);
        totals.up_front += up_front;
        totals.search += cost;
    }
    t.set("tool", Json::Null);
    t.set("shared words", Json::Null);
    t.set("tokens up front", totals.up_front);
    t.set("tokens with search", totals.search);
    t.set("right tool loaded", format!("{} of {} tasks", totals.served, tasks.len()));
    totals
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("target", "Right tool, loaded");
    t.legend("done", "Loaded");
    t.legend("rejected", "Right tool, missed");
    let tools: Vec<Tool> = input["tools"]
        .as_array()
        .iter()
        .map(|item| Tool {
            name: item["name"].as_str().to_string(),
            description: item["description"].as_str().to_string(),
            tokens: item["tokens"].as_i64(),
        })
        .collect();
    let tasks: Vec<Task> = input["tasks"]
        .as_array()
        .iter()
        .map(|item| Task { query: item["query"].as_str().to_string(), needs: item["needs"].as_str().to_string() })
        .collect();
    let ignore = input["ignore"].as_string_vec();
    compare(&tools, &tasks, &ignore, input["top_k"].as_usize(), input["search_tool_tokens"].as_i64(), t);
}
