//! Separately allocated nodes joined by named links: linked lists and trees.
//!
//! The pool (`TracedNodes`) owns every node; an algorithm holds `Node` handles, which are small
//! `Copy` values, and asks the pool about them: `nodes.value(n)`, `nodes.left(n)`,
//! `nodes.set_left(n, m)`. A link that points nowhere is `None`.

use std::panic::Location;

use crate::num::index;
use crate::tracer::{Where, fields};
use crate::{Int, Json, Tracer};

/// A handle to a node of a `TracedNodes` pool. Nodes are numbered from 0 in order of creation.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash, PartialOrd, Ord)]
pub struct Node(usize);

impl Node {
    /// The node's number, in order of creation.
    pub fn id(self) -> usize {
        self.0
    }
}

#[derive(Default)]
struct NodeData {
    value: i64,
    links: Vec<(String, Option<Node>)>,
    keys: Vec<i64>,
    children: Vec<Node>,
}

pub struct TracedNodes {
    t: Tracer,
    id: String,
    nodes: Vec<NodeData>,
}

impl TracedNodes {
    pub(crate) fn new(t: &Tracer, id: &str, layout: &str, at: Where) -> TracedNodes {
        t.emit("nodes.new", fields!["id" => id, "layout" => layout], at);
        TracedNodes {
            t: t.clone(),
            id: id.to_string(),
            nodes: Vec::new(),
        }
    }

    fn data(&self, n: Node) -> &NodeData {
        &self.nodes[n.0]
    }

    fn data_mut(&mut self, n: Node) -> &mut NodeData {
        &mut self.nodes[n.0]
    }

    /// Allocate a node holding this value.
    #[track_caller]
    pub fn create(&mut self, value: impl Int) -> Node {
        self.add(value.to_i64(), Json::Null, Location::caller())
    }

    /// Allocate a node that shows `label` instead of its value.
    #[track_caller]
    pub fn create_labelled(&mut self, value: impl Int, label: &str) -> Node {
        self.add(value.to_i64(), Json::from(label), Location::caller())
    }

    fn add(&mut self, value: i64, label: Json, at: Where) -> Node {
        let node = Node(self.nodes.len());
        self.nodes.push(NodeData {
            value,
            ..NodeData::default()
        });
        self.t.emit(
            "nodes.add",
            fields!["id" => &self.id, "node" => node.0, "value" => value, "label" => label],
            at,
        );
        node
    }

    /// Allocate a node that holds several keys in order, as a B-tree node does.
    #[track_caller]
    pub fn create_keys(&mut self, keys: impl Into<Vec<i64>>) -> Node {
        let node = Node(self.nodes.len());
        let keys = keys.into();
        self.t.emit(
            "nodes.add",
            fields!["id" => &self.id, "node" => node.0, "keys" => keys.as_slice()],
            Location::caller(),
        );
        self.nodes.push(NodeData {
            keys,
            ..NodeData::default()
        });
        node
    }

    /// Release a node that nothing links to any more: it disappears from the picture.
    #[track_caller]
    pub fn free(&mut self, n: Node) {
        self.t.emit(
            "nodes.free",
            fields!["id" => &self.id, "node" => n.0],
            Location::caller(),
        );
    }

    /// Show a named reference to a node, or pointing at nothing with `None`.
    #[track_caller]
    pub fn pointer(&self, name: &str, n: impl Into<Option<Node>>) {
        let node = n.into().map(|n| n.0);
        self.t.emit(
            "nodes.pointer",
            fields!["id" => &self.id, "name" => name, "node" => node],
            Location::caller(),
        );
    }

    /// Stop showing a named reference.
    #[track_caller]
    pub fn drop(&self, name: &str) {
        self.t.emit(
            "nodes.drop",
            fields!["id" => &self.id, "name" => name],
            Location::caller(),
        );
    }

    /// The number of nodes ever created.
    pub fn count(&self) -> usize {
        self.nodes.len()
    }

    // -- one node ----------------------------------------------------------------------------

    /// The node's value, recorded as a read (the node flashes).
    #[track_caller]
    pub fn value(&self, n: Node) -> i64 {
        self.t.emit(
            "nodes.read",
            fields!["id" => &self.id, "node" => n.0],
            Location::caller(),
        );
        self.data(n).value
    }

    #[track_caller]
    pub fn set_value(&mut self, n: Node, value: impl Int) {
        self.data_mut(n).value = value.to_i64();
        self.t.emit(
            "nodes.value",
            fields!["id" => &self.id, "node" => n.0, "value" => value.to_i64()],
            Location::caller(),
        );
    }

    /// The node's value, untraced.
    pub fn peek(&self, n: Node) -> i64 {
        self.data(n).value
    }

    /// The node that link `field` points to. Following a link is not recorded.
    pub fn child(&self, n: Node, field: &str) -> Option<Node> {
        self.data(n)
            .links
            .iter()
            .find(|(name, _)| name == field)
            .and_then(|(_, to)| *to)
    }

    /// Point link `field` at another node, or nowhere with `None`.
    #[track_caller]
    pub fn set_child(&mut self, n: Node, field: &str, to: impl Into<Option<Node>>) {
        let to = to.into();
        let links = &mut self.data_mut(n).links;
        match links.iter_mut().find(|(name, _)| name == field) {
            Some(link) => link.1 = to,
            None => links.push((field.to_string(), to)),
        }
        self.t.emit(
            "nodes.link",
            fields!["id" => &self.id, "node" => n.0, "field" => field, "to" => to.map(|m| m.0)],
            Location::caller(),
        );
    }

    pub fn next(&self, n: Node) -> Option<Node> {
        self.child(n, "next")
    }
    pub fn prev(&self, n: Node) -> Option<Node> {
        self.child(n, "prev")
    }
    pub fn left(&self, n: Node) -> Option<Node> {
        self.child(n, "left")
    }
    pub fn right(&self, n: Node) -> Option<Node> {
        self.child(n, "right")
    }
    pub fn parent(&self, n: Node) -> Option<Node> {
        self.child(n, "parent")
    }
    #[track_caller]
    pub fn set_next(&mut self, n: Node, to: impl Into<Option<Node>>) {
        self.set_child(n, "next", to);
    }
    #[track_caller]
    pub fn set_prev(&mut self, n: Node, to: impl Into<Option<Node>>) {
        self.set_child(n, "prev", to);
    }
    #[track_caller]
    pub fn set_left(&mut self, n: Node, to: impl Into<Option<Node>>) {
        self.set_child(n, "left", to);
    }
    #[track_caller]
    pub fn set_right(&mut self, n: Node, to: impl Into<Option<Node>>) {
        self.set_child(n, "right", to);
    }
    #[track_caller]
    pub fn set_parent(&mut self, n: Node, to: impl Into<Option<Node>>) {
        self.set_child(n, "parent", to);
    }

    #[track_caller]
    pub fn mark(&self, n: Node, state: &str) {
        self.t.emit(
            "nodes.mark",
            fields!["id" => &self.id, "node" => n.0, "state" => state],
            Location::caller(),
        );
    }

    /// Show a few characters beside the node: a height, a bound, a count. "" removes them.
    #[track_caller]
    pub fn note(&self, n: Node, text: impl AsRef<str>) {
        self.t.emit(
            "nodes.note",
            fields!["id" => &self.id, "node" => n.0, "text" => text.as_ref()],
            Location::caller(),
        );
    }

    /// Paint the node "red" or "black", as a red-black tree does. "" removes the paint.
    #[track_caller]
    pub fn colour(&self, n: Node, colour: &str) {
        self.t.emit(
            "nodes.colour",
            fields!["id" => &self.id, "node" => n.0, "colour" => colour],
            Location::caller(),
        );
    }

    // -- nodes of keys (B-trees) -------------------------------------------------------------

    pub fn key_count(&self, n: Node) -> usize {
        self.data(n).keys.len()
    }

    /// Key `i` of a node made with `create_keys`, recorded as a read.
    #[track_caller]
    pub fn key(&self, n: Node, i: impl Int) -> i64 {
        self.t.emit(
            "nodes.read",
            fields!["id" => &self.id, "node" => n.0, "i" => i.to_i64()],
            Location::caller(),
        );
        self.data(n).keys[index(i)]
    }

    /// Key `i`, untraced.
    pub fn peek_key(&self, n: Node, i: impl Int) -> i64 {
        self.data(n).keys[index(i)]
    }

    /// The node's keys, untraced.
    pub fn keys(&self, n: Node) -> &[i64] {
        &self.data(n).keys
    }

    /// Replace the node's keys.
    #[track_caller]
    pub fn set_keys(&mut self, n: Node, keys: impl Into<Vec<i64>>) {
        let keys = keys.into();
        self.t.emit(
            "nodes.keys",
            fields!["id" => &self.id, "node" => n.0, "keys" => keys.as_slice()],
            Location::caller(),
        );
        self.data_mut(n).keys = keys;
    }

    pub fn child_count(&self, n: Node) -> usize {
        self.data(n).children.len()
    }

    /// Child `i` in order. Following a link is not recorded.
    pub fn child_at(&self, n: Node, i: impl Int) -> Node {
        self.data(n).children[index(i)]
    }

    /// The node's ordered children, untraced.
    pub fn children(&self, n: Node) -> &[Node] {
        &self.data(n).children
    }

    /// Replace the node's ordered children. An empty list makes it a leaf.
    #[track_caller]
    pub fn set_children(&mut self, n: Node, children: impl Into<Vec<Node>>) {
        let children = children.into();
        let ids: Vec<usize> = children.iter().map(|c| c.0).collect();
        self.t.emit(
            "nodes.children",
            fields!["id" => &self.id, "node" => n.0, "children" => ids],
            Location::caller(),
        );
        self.data_mut(n).children = children;
    }
}
