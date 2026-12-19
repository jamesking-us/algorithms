//! Message passing in a graph network: every node repeatedly mixes its state with the mean of its neighbours'.
//!
//! One round is one layer. Each node collects the mean of its neighbours' states (the message), combines it
//! with its own state through three weights shared by all nodes, and squashes the result with tanh. After k
//! rounds a node's state depends on everything within k hops, and on nothing further away. A readout then
//! labels each node by the sign of its state. The weights are given in the input: nothing is trained here.

use algoviz::prelude::*;

/// The three numbers every node uses: for its own state, for the mean of its neighbours, and a bias.
struct Layer {
    own: f64,
    neighbours: f64,
    bias: f64,
}

impl Layer {
    fn update(&self, state: f64, message: f64) -> f64 {
        fmath::tanh(self.own * state + self.neighbours * message + self.bias)
    }
}

/// Each node's neighbours, in input order, for the rounds that are not shown edge by edge.
fn neighbour_lists(graph: &TracedGraph) -> Vec<Vec<usize>> {
    let mut lists = vec![Vec::new(); graph.size()];
    for edge in graph.edges() {
        lists[edge.u].push(edge.v);
        lists[edge.v].push(edge.u);
    }
    lists
}

/// One round. Every node reads the states of the round before; none sees a neighbour's new state.
fn message_round(
    graph: &TracedGraph,
    adjacent: &[Vec<usize>],
    layer: &Layer,
    states: &[f64],
    detailed: bool,
) -> Vec<f64> {
    let mut fresh = Vec::new();
    for v in 0..graph.size() {
        let mut total = 0.0;
        if detailed {
            for u in graph.neighbors(v) {
                total += states[u];
            }
        } else {
            for &u in &adjacent[v] {
                total += states[u];
            }
        }
        let count = adjacent[v].len();
        let message = if count > 0 { total / count as f64 } else { 0.0 };
        fresh.push(layer.update(states[v], message));
    }
    fresh
}

/// The class a state stands for: 0 or 1 by its sign, or -1 when it is too close to zero to call.
fn read_out(state: f64, margin: f64) -> i64 {
    if state > margin {
        return 0;
    }
    if state < -margin {
        return 1;
    }
    -1
}

/// Write every node's state beside it and colour the node by what the readout would say now.
fn show(graph: &TracedGraph, states: &[f64], shown: &mut [i64], margin: f64) {
    for v in 0..graph.size() {
        graph.set_value(v, states[v]);
        let label = read_out(states[v], margin);
        if label != shown[v] {
            graph.mark_node(
                v,
                if label == 0 {
                    "done"
                } else if label == 1 {
                    "target"
                } else {
                    "idle"
                },
            );
            shown[v] = label;
        }
    }
}

/// The largest and smallest states, as std::max_element and std::min_element find them.
fn extremes(states: &[f64]) -> (f64, f64) {
    let mut high = states[0];
    let mut low = states[0];
    for &x in states {
        if high < x {
            high = x;
        }
        if x < low {
            low = x;
        }
    }
    (high, low)
}

pub fn run(input: &Json, t: &Tracer) {
    let graph = t.graph("graph", &input["graph"]);
    let weights = &input["weights"];
    let layer = Layer {
        own: weights["self"].as_f64(),
        neighbours: weights["neighbours"].as_f64(),
        bias: weights["bias"].as_f64(),
    };
    let margin = input["margin"].as_f64();
    let mut states = input["features"].as_f64_vec();
    let truth = input["truth"].as_i64_vec();
    let adjacent = neighbour_lists(&graph);
    t.legend("done", "Class A");
    t.legend("target", "Class B");
    let chart = t.plot("states", &["largest", "smallest"], "round", "state");

    let mut shown = vec![-1; graph.size()];
    t.set("round", 0);
    show(&graph, &states, &mut shown, margin);
    let (high, low) = extremes(&states);
    chart.add("largest", 0, high);
    chart.add("smallest", 0, low);

    let rounds = input["rounds"].as_i64();
    let detail = input["detail"].as_i64();
    for r in 1..=rounds {
        t.set("round", r);
        states = message_round(&graph, &adjacent, &layer, &states, r <= detail);
        if r == detail && rounds > detail {
            t.note("Later rounds repeat exactly these steps: from here on only the new states are shown");
        }
        show(&graph, &states, &mut shown, margin);
        let (high, low) = extremes(&states);
        chart.add("largest", r, high);
        chart.add("smallest", r, low);
        t.set("spread", high - low);
    }

    let mut correct = 0;
    let mut undecided = 0;
    for (v, &state) in states.iter().enumerate() {
        let label = read_out(state, margin);
        if label == -1 {
            undecided += 1;
        } else if label == truth[v] {
            correct += 1;
        }
    }
    t.set("correct", correct);
    t.set("undecided", undecided);
    let wrong = graph.size() as i64 - correct - undecided;
    let after = format!("After {rounds} rounds ");
    if undecided > 0 {
        t.note(format!("{after}{undecided} nodes are still undecided: nothing has reached them, or it has faded"));
    } else if wrong > 0 {
        t.note(format!("{after}the states are nearly equal and {wrong} nodes carry the other community's label"));
    } else {
        t.note(format!("{after}every node carries its own community's label"));
    }
}
