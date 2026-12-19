//! A graph with nodes numbered from 0, built from the standard graph input shape.

use std::collections::HashMap;
use std::panic::Location;

use crate::num::index;
use crate::tracer::{Where, fields};
use crate::{Int, Json, Num, Tracer};

/// An edge as `edges()` gives it.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Edge {
    pub u: usize,
    pub v: usize,
    pub weight: f64,
}

pub struct TracedGraph {
    t: Tracer,
    id: String,
    directed: bool,
    labels: Vec<String>,
    adj: Vec<Vec<usize>>,
    weight: HashMap<(usize, usize), f64>, // looked up only, never iterated
    edges: Vec<Edge>,
}

impl TracedGraph {
    pub(crate) fn new(t: &Tracer, id: &str, spec: &Json, layout: Option<&str>, at: Where) -> TracedGraph {
        let directed = spec.get("directed").is_some_and(|d| !d.is_null() && d.as_bool());
        let mut g = TracedGraph {
            t: t.clone(),
            id: id.to_string(),
            directed,
            labels: Vec::new(),
            adj: Vec::new(),
            weight: HashMap::new(),
            edges: Vec::new(),
        };
        let mut nodes = Vec::new();
        for node in spec["nodes"].as_array() {
            let label = &node["label"];
            g.labels.push(label.as_str().to_string());
            nodes.push(Json::object(vec![
                ("label", label.clone()),
                ("x", node["x"].clone()),
                ("y", node["y"].clone()),
            ]));
        }
        g.adj.resize(g.labels.len(), Vec::new());
        let mut edges = Vec::new();
        for edge in spec["edges"].as_array() {
            let u = edge[0].as_usize();
            let v = edge[1].as_usize();
            let w = if edge.len() > 2 { edge[2].clone() } else { Json::Int(1) };
            g.link(u, v, w.as_f64());
            edges.push(Json::Array(vec![Json::from(u), Json::from(v), w]));
        }
        let mut fields =
            fields!["id" => id, "directed" => directed, "nodes" => Json::Array(nodes), "edges" => Json::Array(edges)];
        if let Some(layout) = layout {
            fields.push(("layout", Json::from(layout)));
        }
        t.emit("graph.new", fields, at);
        g
    }

    fn link(&mut self, u: usize, v: usize, weight: f64) {
        self.edges.push(Edge { u, v, weight });
        self.adj[u].push(v);
        self.weight.insert((u, v), weight);
        if !self.directed {
            self.adj[v].push(u);
            self.weight.insert((v, u), weight);
        }
    }

    /// The number of nodes.
    pub fn size(&self) -> usize {
        self.labels.len()
    }

    pub fn directed(&self) -> bool {
        self.directed
    }

    pub fn label(&self, node: impl Int) -> &str {
        &self.labels[index(node)]
    }

    /// The weight of edge u-v (1 if the input gives none).
    #[track_caller]
    pub fn weight(&self, u: impl Int, v: impl Int) -> f64 {
        match self.weight.get(&(index(u), index(v))) {
            Some(w) => *w,
            None => panic!("there is no edge {}-{}", u.to_i64(), v.to_i64()),
        }
    }

    /// All edges in input order, untraced.
    pub fn edges(&self) -> &[Edge] {
        &self.edges
    }

    /// The neighbours of u in input order. Each one is recorded as an edge inspection when the
    /// iterator produces it. The iterator holds its own copy of the list, so the graph can be
    /// changed inside the loop.
    #[track_caller]
    pub fn neighbors(&self, u: impl Int) -> Neighbors {
        let u = index(u);
        Neighbors {
            t: self.t.clone(),
            id: self.id.clone(),
            u,
            list: self.adj[u].clone(),
            k: 0,
            at: Location::caller(),
        }
    }

    /// The neighbours of u, untraced.
    pub fn adjacent(&self, u: impl Int) -> &[usize] {
        &self.adj[index(u)]
    }

    /// Record that edge u-v is being examined, for algorithms that walk the edge list.
    #[track_caller]
    pub fn inspect(&self, u: impl Int, v: impl Int) {
        self.t.emit(
            "graph.inspect",
            fields!["id" => &self.id, "u" => u.to_i64(), "v" => v.to_i64()],
            Location::caller(),
        );
    }

    #[track_caller]
    pub fn mark_node(&self, node: impl Int, state: &str) {
        self.t.emit(
            "graph.node",
            fields!["id" => &self.id, "node" => node.to_i64(), "state" => state],
            Location::caller(),
        );
    }

    #[track_caller]
    pub fn mark_edge(&self, u: impl Int, v: impl Int, state: &str) {
        self.t.emit(
            "graph.edge",
            fields!["id" => &self.id, "u" => u.to_i64(), "v" => v.to_i64(), "state" => state],
            Location::caller(),
        );
    }

    /// Show a number beside a node.
    #[track_caller]
    pub fn set_value(&self, node: impl Int, value: impl Num) {
        self.t.emit(
            "graph.value",
            fields!["id" => &self.id, "node" => node.to_i64(), "value" => value.to_f64()],
            Location::caller(),
        );
    }

    /// Remove the number beside a node.
    #[track_caller]
    pub fn clear_value(&self, node: impl Int) {
        self.t.emit(
            "graph.value",
            fields!["id" => &self.id, "node" => node.to_i64(), "value" => Json::Null],
            Location::caller(),
        );
    }

    /// Change the weight of edge u-v (both ways if undirected), as `weight()` and `edges()` see it.
    #[track_caller]
    pub fn set_weight(&mut self, u: impl Int, v: impl Int, weight: impl Num) {
        let (a, b, w) = (index(u), index(v), weight.to_f64());
        self.weight.insert((a, b), w);
        if !self.directed {
            self.weight.insert((b, a), w);
        }
        let directed = self.directed;
        if let Some(edge) = self
            .edges
            .iter_mut()
            .find(|e| (e.u == a && e.v == b) || (!directed && e.u == b && e.v == a))
        {
            edge.weight = w;
        }
        self.t.emit(
            "graph.weight",
            fields!["id" => &self.id, "u" => u.to_i64(), "v" => v.to_i64(), "weight" => w],
            Location::caller(),
        );
    }

    /// Show text such as "3/5" on edge u-v in place of its weight.
    #[track_caller]
    pub fn label_edge(&self, u: impl Int, v: impl Int, text: &str) {
        self.t.emit(
            "graph.label",
            fields!["id" => &self.id, "u" => u.to_i64(), "v" => v.to_i64(), "text" => text],
            Location::caller(),
        );
    }

    /// Show the weight on edge u-v again.
    #[track_caller]
    pub fn clear_edge_label(&self, u: impl Int, v: impl Int) {
        self.t.emit(
            "graph.label",
            fields!["id" => &self.id, "u" => u.to_i64(), "v" => v.to_i64(), "text" => Json::Null],
            Location::caller(),
        );
    }

    /// Add a node and return its number.
    #[track_caller]
    pub fn add_node(&mut self, label: &str) -> usize {
        self.grow(label, Json::Null, Json::Null, Location::caller())
    }

    /// Add a node with layout hints x and y in 0..1.
    #[track_caller]
    pub fn add_node_at(&mut self, label: &str, x: impl Num, y: impl Num) -> usize {
        self.grow(
            label,
            Json::from(x.to_f64()),
            Json::from(y.to_f64()),
            Location::caller(),
        )
    }

    fn grow(&mut self, label: &str, x: Json, y: Json, at: Where) -> usize {
        self.labels.push(label.to_string());
        self.adj.push(Vec::new());
        let node = self.labels.len() - 1;
        self.t.emit(
            "graph.add_node",
            fields!["id" => &self.id, "node" => node, "label" => label, "x" => x, "y" => y],
            at,
        );
        node
    }

    /// Add edge u-v of weight 1. It comes after every existing edge in `edges()` and in the
    /// neighbour lists.
    #[track_caller]
    pub fn add_edge(&mut self, u: impl Int, v: impl Int) {
        self.add_weighted_edge(u, v, 1.0);
    }

    /// Add edge u-v with this weight.
    #[track_caller]
    pub fn add_weighted_edge(&mut self, u: impl Int, v: impl Int, weight: impl Num) {
        let w = weight.to_f64();
        self.link(index(u), index(v), w);
        self.t.emit(
            "graph.add_edge",
            fields!["id" => &self.id, "u" => u.to_i64(), "v" => v.to_i64(), "weight" => w],
            Location::caller(),
        );
    }

    /// Remove edge u-v (the first one, if there are several; either way round if undirected).
    #[track_caller]
    pub fn remove_edge(&mut self, u: impl Int, v: impl Int) {
        let (a, b) = (index(u), index(v));
        let directed = self.directed;
        let same = |e: &Edge| (e.u == a && e.v == b) || (!directed && e.u == b && e.v == a);
        let Some(k) = self.edges.iter().position(same) else {
            panic!("there is no edge {a}-{b}");
        };
        let edge = self.edges.remove(k);
        self.unlink(edge.u, edge.v);
        if !directed {
            self.unlink(edge.v, edge.u);
        }
        if !self.edges.iter().any(same) {
            self.weight.remove(&(a, b));
            if !directed {
                self.weight.remove(&(b, a));
            }
        }
        self.t.emit(
            "graph.remove_edge",
            fields!["id" => &self.id, "u" => u.to_i64(), "v" => v.to_i64()],
            Location::caller(),
        );
    }

    fn unlink(&mut self, from: usize, to: usize) {
        let list = &mut self.adj[from];
        if let Some(k) = list.iter().position(|&x| x == to) {
            list.remove(k);
        }
    }
}

/// The neighbours of a node; see `TracedGraph::neighbors`.
pub struct Neighbors {
    t: Tracer,
    id: String,
    u: usize,
    list: Vec<usize>,
    k: usize,
    at: Where,
}

impl Iterator for Neighbors {
    type Item = usize;

    fn next(&mut self) -> Option<usize> {
        let v = *self.list.get(self.k)?;
        self.k += 1;
        self.t.emit(
            "graph.inspect",
            fields!["id" => &self.id, "u" => self.u, "v" => v],
            self.at,
        );
        Some(v)
    }
}
