//! Belief propagation (sum-product): find the marginal probability of every variable of a graphical model
//! by passing messages along its edges. A message from i to j says, for each value of j, how well that value
//! fits everything on i's side of the edge. On a tree two sweeps give the exact marginals; on a graph with a
//! loop the same updates are simply repeated, and the answer is an approximation.

use algoviz::prelude::*;

type Pair = [f64; 2]; // a number for the value 0 and a number for the value 1
type Table = [Pair; 2]; // [value of first end][value of second end]

fn normalised(weights: Pair) -> Pair {
    let total = weights[0] + weights[1];
    [weights[0] / total, weights[1] / total]
}

/// A probability as text with two decimals, the same in every language.
fn two_places(p: f64) -> String {
    let hundredths = (p * 100.0 + 0.5) as i64;
    format!("{}.{}{}", hundredths / 100, hundredths / 10 % 10, hundredths % 10)
}

/// A probability rounded to three decimals, for showing.
fn three_places(p: f64) -> f64 {
    (p * 1000.0 + 0.5) as i64 as f64 / 1000.0
}

/// A probability as text with three decimals and no leading zero, short enough for a table cell.
fn cell_text(p: f64) -> String {
    let thousandths = (p * 1000.0 + 0.5) as i64;
    if thousandths >= 1000 {
        return "1".to_string();
    }
    format!(".{}{}{}", thousandths / 100, thousandths / 10 % 10, thousandths % 10)
}

/// Binary variables, each with its own evidence (a weight for 0 and for 1), and a table on every
/// edge giving a weight to each pair of values of its two ends. The probability of a full assignment
/// is proportional to the product of all those weights.
struct Model {
    graph: TracedGraph,
    evidence: Vec<Pair>,
    count: usize,
    source: Vec<usize>,
    target: Vec<usize>,
    message: Vec<Pair>,
    ends: Vec<[usize; 2]>,
    tables: Vec<Table>,
    incoming: Vec<Vec<usize>>, // the messages that arrive at each variable
}

impl Model {
    fn new(evidence_list: &Json, edges: &Json, graph: TracedGraph) -> Model {
        let evidence: Vec<Pair> =
            evidence_list.as_array().iter().map(|pair| [pair[0].as_f64(), pair[1].as_f64()]).collect();
        let count = evidence.len();
        let mut incoming = vec![Vec::new(); count];
        let mut ends = Vec::new();
        let mut tables = Vec::new();
        let mut source = Vec::new();
        let mut target = Vec::new();
        // Each edge carries two messages. Message 2e goes from its first end to its second, 2e + 1 back.
        for edge in edges.as_array() {
            let u = edge[0].as_usize();
            let v = edge[1].as_usize();
            let table = &edge[2];
            ends.push([u, v]);
            tables.push([[table[0][0].as_f64(), table[0][1].as_f64()], [table[1][0].as_f64(), table[1][1].as_f64()]]);
            source.push(u);
            source.push(v);
            target.push(v);
            target.push(u);
        }
        let message = vec![[0.5, 0.5]; source.len()];
        for (m, &to) in target.iter().enumerate() {
            incoming[to].push(m);
        }
        Model { graph, evidence, count, source, target, message, ends, tables, incoming }
    }

    /// Message m worked out from the messages given. For each value of the receiver: sum, over
    /// the sender's values, of the sender's evidence, times the edge's weight, times every message
    /// the sender has received except the one from the receiver.
    fn computed(&self, m: usize, messages: &[Pair]) -> Pair {
        let i = self.source[m];
        let mut result = [0.0, 0.0];
        for (to_value, slot) in result.iter_mut().enumerate() {
            for from_value in 0..2 {
                let mut product = self.evidence[i][from_value] * self.compatibility(m, from_value, to_value);
                for &other in &self.incoming[i] {
                    if other != (m ^ 1) {
                        // m ^ 1 is the message coming back along the same edge
                        product *= messages[other][from_value];
                    }
                }
                *slot += product;
            }
        }
        normalised(result)
    }

    /// A variable's marginal as the messages have it: its evidence times every incoming message.
    fn belief(&self, i: usize) -> Pair {
        let mut weights = self.evidence[i];
        for &m in &self.incoming[i] {
            weights[0] *= self.message[m][0];
            weights[1] *= self.message[m][1];
        }
        normalised(weights)
    }

    /// Compute one message from the current ones and show it on its edge.
    fn send(&mut self, m: usize) {
        self.message[m] = self.computed(m, &self.message);
        self.graph.label_edge(self.source[m], self.target[m], &two_places(self.message[m][1]));
    }

    fn show_beliefs(&self) {
        for i in 0..self.count {
            self.graph.set_value(i, three_places(self.belief(i)[1]));
        }
    }

    /// Whether the graph is connected and has no loop: one edge fewer than it has variables.
    fn is_tree(&self) -> bool {
        if self.ends.len() + 1 != self.count {
            return false;
        }
        let mut reached = vec![false; self.count];
        reached[0] = true;
        let mut stack = vec![0];
        while let Some(i) = stack.pop() {
            for &m in &self.incoming[i] {
                let from = self.source[m];
                if !reached[from] {
                    reached[from] = true;
                    stack.push(from);
                }
            }
        }
        reached.iter().all(|&seen| seen)
    }

    /// The first sweep: every variable below i sends towards i, then i sends towards the root.
    /// `towards` is the message i sends upwards, or None at the root.
    fn collect(&mut self, i: usize, towards: Option<usize>) {
        let incoming = self.incoming[i].clone();
        for m in incoming {
            if towards.is_none_or(|up| m != (up ^ 1)) {
                // not the message from above
                self.collect(self.source[m], Some(m));
            }
        }
        if let Some(up) = towards {
            self.send(up);
            self.graph.mark_edge(self.source[up], self.target[up], "path");
        }
    }

    /// The second sweep: i sends to every variable below it, and they pass it on downwards.
    /// `towards` is the message i sent upwards in the first sweep, or None at the root.
    fn distribute(&mut self, i: usize, towards: Option<usize>) {
        let incoming = self.incoming[i].clone();
        for m in incoming {
            if towards.is_none_or(|up| m != (up ^ 1)) {
                let down = m ^ 1; // the answer to the message that came up this edge
                self.send(down);
                self.graph.mark_edge(i, self.target[down], "path");
                self.distribute(self.target[down], Some(m));
            }
        }
    }

    /// The true probability that each variable is 1, by adding up all 2^n assignments.
    fn exact(&self) -> Vec<f64> {
        let mut total = 0.0;
        let mut ones = vec![0.0; self.count];
        for assignment in 0..(1usize << self.count) {
            let mut weight = 1.0;
            for i in 0..self.count {
                weight *= self.evidence[i][(assignment >> i) & 1];
            }
            for (e, ends) in self.ends.iter().enumerate() {
                let first = (assignment >> ends[0]) & 1;
                let second = (assignment >> ends[1]) & 1;
                weight *= self.tables[e][first][second];
            }
            total += weight;
            for (i, one) in ones.iter_mut().enumerate() {
                if (assignment >> i) & 1 == 1 {
                    *one += weight;
                }
            }
        }
        for one in ones.iter_mut() {
            *one /= total;
        }
        ones
    }

    /// The edge's weight for the sender of message m having one value and the receiver another.
    fn compatibility(&self, m: usize, from_value: usize, to_value: usize) -> f64 {
        let table = &self.tables[m / 2];
        if m.is_multiple_of(2) { table[from_value][to_value] } else { table[to_value][from_value] }
    }
}

/// Repeat the message update on every edge, all messages at once from the round before, until
/// no message moves by more than `tolerance`. Returns the rounds run, or None if it never settled.
fn loopy(model: &mut Model, max_rounds: i64, tolerance: f64, watch: usize, truth: f64, t: &Tracer) -> Option<i64> {
    let y_label = format!("P({} = 1)", model.graph.label(watch));
    let chart = t.plot("belief", &["loopy belief", "exact"], "round", y_label.as_str());
    chart.add("loopy belief", 0, model.belief(watch)[1]);
    chart.add("exact", 0, truth);
    for round in 1..=max_rounds {
        t.set("round", round);
        let fresh: Vec<Pair> = (0..model.message.len()).map(|m| model.computed(m, &model.message)).collect();
        let mut change = 0.0;
        for m in 0..fresh.len() {
            let mut moved = fresh[m][1] - model.message[m][1];
            if moved < 0.0 {
                moved = -moved;
            }
            if moved > change {
                change = moved;
            }
            let text = two_places(fresh[m][1]);
            if round == 1 || text != two_places(model.message[m][1]) {
                model.graph.label_edge(model.source[m], model.target[m], &text);
            }
        }
        model.message = fresh;
        model.show_beliefs();
        chart.add("loopy belief", round, model.belief(watch)[1]);
        chart.add("exact", round, truth);
        if change < tolerance {
            return Some(round);
        }
    }
    None
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("path", "Message sent");
    t.legend("done", "Agrees with the exact answer");
    t.legend("target", "Differs from the exact answer");
    let names: Vec<String> =
        input["variables"].as_array().iter().map(|variable| variable["label"].as_str().to_string()).collect();
    let mut arcs = Vec::new();
    for edge in input["edges"].as_array() {
        arcs.push(Json::Array(vec![edge[0].clone(), edge[1].clone()]));
        arcs.push(Json::Array(vec![edge[1].clone(), edge[0].clone()]));
    }
    let graph = t.graph(
        "model",
        &Json::object(vec![
            ("directed", Json::from(true)),
            ("nodes", input["variables"].clone()),
            ("edges", Json::Array(arcs)),
        ]),
    );
    let mut model = Model::new(&input["evidence"], &input["edges"], graph);
    let mut table = t.table("marginals", &names, &["evidence", "belief", "exact"]);
    for i in 0..model.count {
        table.set_text(i, 0, &cell_text(normalised(model.evidence[i])[1]));
    }
    let truth = model.exact();
    let summary = if model.is_tree() {
        t.note(format!("The graph is a tree. First sweep: every variable sends towards {}, leaves first", names[0]));
        model.collect(0, None);
        t.note(format!("Second sweep: {} sends back out, and each variable passes it on", names[0]));
        model.distribute(0, None);
        model.show_beliefs();
        "Two sweeps, one message each way on every edge".to_string()
    } else {
        t.note(
            "The graph has a loop, so no order of sending finishes the job. Every edge starts with 0.50 each way and \
             all messages are updated together, round after round",
        );
        let max_rounds = input["max_rounds"].as_i64();
        let watch = input["watch"].as_usize();
        let rounds = loopy(&mut model, max_rounds, input["tolerance"].as_f64(), watch, truth[watch], t);
        match rounds {
            Some(rounds) => format!("The messages settled after {rounds} rounds"),
            None => format!("The messages were still moving after {max_rounds} rounds"),
        }
    };
    let mut worst = 0.0;
    for (i, &exact) in truth.iter().enumerate() {
        let belief = model.belief(i)[1];
        table.set_text(i, 1, &cell_text(belief));
        table.set_text(i, 2, &cell_text(exact));
        let gap = if belief > exact { belief - exact } else { exact - belief };
        table.mark(i, 1, if gap < 0.0005 { "done" } else { "target" });
        if gap > worst {
            worst = gap;
        }
    }
    let assignments = (1i64 << model.count).to_string();
    if worst < 0.0005 {
        t.note(format!("{summary}. Every belief equals the marginal found by adding up all {assignments} assignments"));
    } else if worst < 0.01 {
        t.note(format!(
            "{summary}. Every belief is within 0.01 of the marginal found by adding up all {assignments} assignments: close, but not exact"
        ));
    } else {
        t.note(format!(
            "{summary}. The beliefs are off by up to {} from the marginals found by adding up all {assignments} assignments",
            two_places(worst)
        ));
    }
}
