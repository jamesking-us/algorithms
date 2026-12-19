//! Activation patching: find which parts of a network carry a behaviour by transplanting activations between two runs.
//!
//! The network is run on a clean input and on a corrupted input that changes its answer. Then, for one
//! component at a time, the corrupted run is repeated with that component's activation overwritten by its
//! value from the clean run. How far the output moves back towards the clean output is that component's
//! share of the behaviour, on this pair of inputs. The network is small and fixed: its weights are the input.

use std::collections::BTreeMap;

use algoviz::prelude::*;

/// A feed-forward network given as a graph: an edge u -> v with weight w feeds w times u's activation into v.
///
/// Nodes are listed so that every edge runs forward. A node with no incoming edge is an input. Every other
/// node adds up what its edges bring and applies ReLU, except the last node, the output, which only adds.
struct Network {
    size: usize,
    incoming: Vec<Vec<(usize, f64)>>,
    inputs: Vec<usize>,
    output: usize,
}

impl Network {
    fn new(graph: &TracedGraph) -> Network {
        let size = graph.size();
        let mut incoming = vec![Vec::new(); size];
        for edge in graph.edges() {
            incoming[edge.v].push((edge.u, edge.weight));
        }
        let inputs = (0..size).filter(|&v| incoming[v].is_empty()).collect();
        Network { size, incoming, inputs, output: size - 1 }
    }

    /// The units that can be patched: everything between the inputs and the output.
    fn components(&self) -> Vec<usize> {
        (0..self.size).filter(|&v| !self.incoming[v].is_empty() && v != self.output).collect()
    }

    /// Every node's activation for the given input values. A patched node takes the given value instead.
    fn run(&self, values: &[f64], patch: &BTreeMap<usize, f64>) -> Vec<f64> {
        let mut activation = vec![0.0; self.size];
        for (k, &input) in self.inputs.iter().enumerate() {
            activation[input] = values[k];
        }
        for v in 0..self.size {
            if let Some(&held) = patch.get(&v) {
                activation[v] = held;
            } else if !self.incoming[v].is_empty() {
                let mut total = 0.0;
                for &(u, weight) in &self.incoming[v] {
                    total += weight * activation[u];
                }
                activation[v] = if v == self.output || total > 0.0 { total } else { 0.0 };
            }
        }
        activation
    }
}

type Shown = Vec<Option<f64>>;

/// Show a run node by node: each node's incoming edges light up, then its activation appears.
fn show_forward(network: &Network, graph: &TracedGraph, shown: &mut Shown, activation: &[f64]) {
    for v in 0..network.size {
        for &(u, _) in &network.incoming[v] {
            graph.inspect(u, v);
        }
        graph.set_value(v, activation[v]);
        shown[v] = Some(activation[v]);
    }
}

/// Put a run's activations beside the nodes, touching only those that differ from what is on screen.
fn display(graph: &TracedGraph, shown: &mut Shown, activation: &[f64]) {
    for (v, &value) in activation.iter().enumerate() {
        if shown[v] != Some(value) {
            graph.set_value(v, value);
            shown[v] = Some(value);
        }
    }
}

/// A share as a whole percentage, rounded half away from zero.
fn percent(share: f64) -> i64 {
    let scaled = share * 100.0;
    if scaled >= 0.0 { (scaled + 0.5) as i64 } else { -((-scaled + 0.5) as i64) }
}

/// The two runs every patch is measured between.
struct Runs<'a> {
    clean: &'a [f64],
    corrupted: &'a [f64],
    corrupted_input: &'a [f64],
}

/// Re-run the corrupted input with these units held at their clean values; record the share restored.
fn patch_and_measure(
    network: &Network,
    graph: &TracedGraph,
    table: &mut TracedGrid,
    row: usize,
    units: &[usize],
    runs: &Runs,
    shown: &mut Shown,
) -> i64 {
    let mut patch = BTreeMap::new();
    for &v in units {
        graph.mark_node(v, "pivot");
        patch.insert(v, runs.clean[v]);
    }
    let patched = network.run(runs.corrupted_input, &patch);
    display(graph, shown, &patched);
    let out = network.output;
    table.set_real(row, 2, patched[out]);
    let restored = percent((patched[out] - runs.corrupted[out]) / (runs.clean[out] - runs.corrupted[out]));
    table.set(row, 3, restored);
    for &v in units {
        graph.mark_node(v, "idle");
    }
    display(graph, shown, runs.corrupted);
    restored
}

pub fn run(input: &Json, t: &Tracer) {
    let graph = t.graph("network", &input["network"]);
    let network = Network::new(&graph);
    t.legend("pivot", "Patched");
    let components = network.components();
    let groups: Vec<Vec<usize>> = input["together"]
        .as_array()
        .iter()
        .map(|group| group.as_array().iter().map(|v| v.as_usize()).collect())
        .collect();
    let mut rows: Vec<String> = components.iter().map(|&v| graph.label(v).to_string()).collect();
    for group in &groups {
        let names: Vec<&str> = group.iter().map(|&v| graph.label(v)).collect();
        rows.push(names.join("+"));
    }
    let mut table = t.table("patching", &rows, &["clean", "corrupted", "output", "restored %"]);
    let mut shown: Shown = vec![None; network.size];
    let out = network.output;

    let clean = network.run(&input["clean"].as_f64_vec(), &BTreeMap::new());
    show_forward(&network, &graph, &mut shown, &clean);
    for (k, &v) in components.iter().enumerate() {
        table.set_real(k, 0, clean[v]);
    }
    t.set("clean output", clean[out]);

    t.note("The corrupted input: only the activations that change are rewritten");
    let corrupted_input = input["corrupted"].as_f64_vec();
    let corrupted = network.run(&corrupted_input, &BTreeMap::new());
    display(&graph, &mut shown, &corrupted);
    for (k, &v) in components.iter().enumerate() {
        table.set_real(k, 1, corrupted[v]);
    }
    t.set("corrupted output", corrupted[out]);
    if clean[out] == corrupted[out] {
        t.note("Both inputs give the same output: there is no difference for a patch to restore");
        return;
    }

    let runs = Runs { clean: &clean, corrupted: &corrupted, corrupted_input: &corrupted_input };
    let mut single = Vec::new();
    for (k, &v) in components.iter().enumerate() {
        single.push(patch_and_measure(&network, &graph, &mut table, k, &[v], &runs, &mut shown));
    }
    let mut best = 0;
    for k in 0..components.len() {
        if single[k] > single[best] {
            best = k;
        }
    }
    if !components.is_empty() {
        t.note(format!("Patching {} alone restores {}% of the clean output", rows[best], single[best]));
    }
    for (k, group) in groups.iter().enumerate() {
        let row = components.len() + k;
        let together = patch_and_measure(&network, &graph, &mut table, row, group, &runs, &mut shown);
        let mut apart = 0;
        for &v in group {
            for (c, &component) in components.iter().enumerate() {
                if component == v {
                    apart += single[c];
                }
            }
        }
        t.note(format!(
            "Patched together, {} restore {}%; their single patches add up to {}%",
            rows[row], together, apart
        ));
    }
}
