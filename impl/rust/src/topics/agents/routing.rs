//! Routing: classify each incoming request and send it to the handler that specialises in its kind. The
//! classifier here is a stand-in for a model: it counts how many of the request's words are on each
//! route's keyword list, picks the highest count, and falls back to a default route when no count
//! reaches a threshold. Costs are illustrative.

use algoviz::prelude::*;

const ROUTER: usize = 0; // node 0 of the graph; nodes 1 .. m are the routes, and the last node is the default

type Words = Vec<String>;

#[allow(dead_code)]
struct Routed {
    chosen: Vec<usize>, // the node chosen for each request
    cost: i64,
}

fn split(text: &str) -> Words {
    text.split_whitespace().map(str::to_string).collect()
}

/// How many of the words are keywords of a route. This is the whole of the stand-in classifier.
fn keyword_score(words: &[String], keywords: &[String]) -> i64 {
    let mut score = 0;
    for word in words {
        if keywords.contains(word) {
            score += 1;
        }
    }
    score
}

/// The traced views the router works on.
struct Views<'a> {
    g: &'a TracedGraph,
    scores: &'a mut TracedGrid,
    t: &'a Tracer,
}

/// Route every request. keywords[r] belongs to route node r + 1, costs[v] is what the handler at node v
/// charges for one request, and expected[i] is the node request i was meant for.
fn route_requests(
    v: Views,
    keywords: &[Words],
    costs: &[i64],
    min_score: i64,
    requests: &[String],
    expected: &[usize],
) -> Routed {
    let Views { g, scores, t } = v;
    let m = keywords.len();
    let fallback = m + 1;
    let count = requests.len();
    let mut handled = vec![0; m + 2];
    let mut chosen = Vec::new();
    let mut cost = 0;
    let mut wrong = 0;
    let mut last: Option<usize> = None;
    for i in 0..count {
        if let Some(last) = last {
            g.mark_node(last, "visited");
        }
        let row = scores.add_labelled_row(&requests[i]);
        let words = split(&requests[i]);
        let mut best = fallback;
        let mut best_score = 0;
        for r in 0..m {
            g.inspect(ROUTER, r + 1);
            let score = keyword_score(&words, &keywords[r]);
            scores.set(row, r, score);
            if score > best_score {
                // a tie stays with the earlier route
                best_score = score;
                best = r + 1;
            }
        }
        if best_score < min_score {
            best = fallback; // too little evidence for any route
        }
        g.mark_edge(ROUTER, best, "path");
        g.mark_node(best, "active");
        scores.mark(row, best - 1, "path");
        handled[best] += 1;
        g.set_value(best, handled[best]);
        cost += costs[best];
        t.set("cost", cost);
        if best != expected[i] {
            wrong += 1;
            scores.mark(row, best - 1, "rejected");
            t.note(format!(
                "Misrouted: this request was meant for {}, but the count sends it to {}",
                g.label(expected[i]),
                g.label(best)
            ));
        }
        chosen.push(best);
        last = Some(best);
    }
    let mut dearest = 0;
    for &c in &costs[1..=m + 1] {
        dearest = dearest.max(c);
    }
    t.note(format!(
        "{} of {count} requests reached the handler they were meant for. The cost is {cost}; sending every request \
         to the dearest handler would cost {}",
        count - wrong,
        count as i64 * dearest
    ));
    Routed { chosen, cost }
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("path", "Chosen route");
    t.legend("active", "Handling");
    t.legend("visited", "Has handled");
    t.legend("rejected", "Misrouted");
    let g = t.graph("routes", &input["graph"]);
    let columns: Vec<String> = (1..g.size()).map(|v| g.label(v).to_string()).collect();
    let mut scores = t.table("scores", NO_LABELS, &columns);
    let keywords: Vec<Words> = input["keywords"].as_array().iter().map(Json::as_string_vec).collect();
    let mut requests = Vec::new();
    let mut expected = Vec::new();
    for request in input["requests"].as_array() {
        requests.push(request["text"].as_str().to_string());
        expected.push(request["expected"].as_usize());
    }
    route_requests(
        Views { g: &g, scores: &mut scores, t },
        &keywords,
        &input["costs"].as_i64_vec(),
        input["min_score"].as_i64(),
        &requests,
        &expected,
    );
}
