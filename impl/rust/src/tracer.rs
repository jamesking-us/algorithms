//! The tracer: writes trace events (spec/trace-v1.md) and makes the traced structures.

use std::cell::RefCell;
use std::collections::HashMap;
use std::fmt::Write as _;
use std::io::Write;
use std::panic::Location;
use std::rc::Rc;

use crate::json::{Json, write_string};
use crate::{
    Int, TracedArray, TracedBuckets, TracedGraph, TracedGrid, TracedList, TracedNet, TracedNodes, TracedPegs,
    TracedPlane, TracedPlot, TracedPriorityQueue, TracedQueue, TracedStack, TracedSymbolList,
    TracedSymbolPriorityQueue, TracedSymbolQueue, TracedSymbolStack, TracedText,
};

/// The fields of one event, after `op` and before `line`.
pub(crate) type Fields = Vec<(&'static str, Json)>;

/// Where an event came from: the line of the topic's call, found by `#[track_caller]`.
pub(crate) type Where = &'static Location<'static>;

/// `fields!["id" => &self.id, "i" => i]`: event fields, each value converted with `Json::from`.
macro_rules! fields {
    ($($key:literal => $value:expr),* $(,)?) => {
        vec![$(($key, $crate::Json::from($value))),*]
    };
}
pub(crate) use fields;

/// Options for a chart (`Tracer::plot_with`): a logarithmic vertical axis, a fixed vertical range
/// in place of one fitted to the data, and series drawn as step functions.
///
/// ```
/// # use algoviz::prelude::*;
/// # let t = Tracer::none();
/// let chart = t.plot_with("cost", &["total"], "step", "cost",
///                         &PlotOptions { log_y: true, steps: &["total"], ..Default::default() });
/// chart.add("total", 1, 2.5);
/// ```
#[derive(Clone, Copy, Debug, Default)]
pub struct PlotOptions<'a> {
    pub log_y: bool,
    pub y_range: Option<(f64, f64)>,
    pub steps: &'a [&'a str],
}

/// An empty list of labels, for calls such as `t.table("log", NO_LABELS, &columns)` where
/// `&[]` alone leaves the element type unknown.
pub const NO_LABELS: &[&str] = &[];

enum Sink {
    None,
    Writer(Box<dyn Write>),
    Memory(Vec<u8>),
}

struct Inner {
    sink: Sink,
    paused: bool,
    kinds: HashMap<String, String>, // structure id -> kind, e.g. "a" -> "array"
}

/// Writes trace events. A `Tracer` is a cheap handle: cloning it gives another handle to the
/// same trace, which is how every traced structure records into it. Topics receive `&Tracer`.
#[derive(Clone)]
pub struct Tracer {
    inner: Rc<RefCell<Inner>>,
}

impl Tracer {
    fn with_sink(sink: Sink) -> Tracer {
        Tracer {
            inner: Rc::new(RefCell::new(Inner {
                sink,
                paused: false,
                kinds: HashMap::new(),
            })),
        }
    }

    /// A tracer that writes JSON Lines to `out`. Give it a buffered writer.
    pub fn new(out: impl Write + 'static) -> Tracer {
        Tracer::with_sink(Sink::Writer(Box::new(out)))
    }

    /// A tracer that records nothing, for running an algorithm untraced.
    pub fn none() -> Tracer {
        Tracer::with_sink(Sink::None)
    }

    /// A tracer that keeps the trace in memory; read it with `output`. For tests.
    pub fn in_memory() -> Tracer {
        Tracer::with_sink(Sink::Memory(Vec::new()))
    }

    /// What an in-memory tracer has recorded so far.
    pub fn output(&self) -> String {
        match &self.inner.borrow().sink {
            Sink::Memory(bytes) => String::from_utf8_lossy(bytes).into_owned(),
            _ => String::new(),
        }
    }

    pub fn enabled(&self) -> bool {
        !matches!(self.inner.borrow().sink, Sink::None)
    }

    /// Write out anything buffered.
    pub fn flush(&self) -> std::io::Result<()> {
        match &mut self.inner.borrow_mut().sink {
            Sink::Writer(out) => out.flush(),
            _ => Ok(()),
        }
    }

    /// Stop recording until `resume`. The algorithm runs on; its steps are just not shown.
    pub fn pause(&self) {
        self.inner.borrow_mut().paused = true;
    }

    pub fn resume(&self) {
        self.inner.borrow_mut().paused = false;
    }

    // -- general events --------------------------------------------------------------------

    /// Show a caption.
    #[track_caller]
    pub fn note(&self, text: impl AsRef<str>) {
        self.emit("note", fields!["text" => text.as_ref()], Location::caller());
    }

    /// Call a mark state by another name in the legend and captions, e.g. "done" -> "Alive".
    #[track_caller]
    pub fn legend(&self, state: &str, name: &str) {
        self.emit("legend", fields!["state" => state, "name" => name], Location::caller());
    }

    /// Show a named variable: a number, a string, a bool, a list, an `Option` or any `Json`.
    /// `Json::Null` removes it.
    #[track_caller]
    pub fn set(&self, name: impl AsRef<str>, value: impl Into<Json>) {
        self.emit(
            "var",
            fields!["name" => name.as_ref(), "value" => value.into()],
            Location::caller(),
        );
    }

    /// Push a frame on the displayed call stack: `t.enter("sort", &[("lo", lo.into()), ("hi", hi.into())])`.
    #[track_caller]
    pub fn enter(&self, name: &str, args: &[(&str, Json)]) {
        let args = Json::Object(args.iter().map(|(k, v)| (k.to_string(), v.clone())).collect());
        self.emit("call", fields!["name" => name, "args" => args], Location::caller());
    }

    /// Pop the top frame of the displayed call stack.
    #[track_caller]
    pub fn exit(&self) {
        self.emit("return", Vec::new(), Location::caller());
    }

    // -- structures ------------------------------------------------------------------------

    /// An array of integers, drawn as a row of bars.
    #[track_caller]
    pub fn array(&self, id: &str, values: impl Into<Vec<i64>>) -> TracedArray {
        TracedArray::new(self, id, values.into(), None, None, Location::caller())
    }

    /// An array with a layout: "heap" also draws it as the binary tree a heap stores in it.
    #[track_caller]
    pub fn array_with_layout(&self, id: &str, values: impl Into<Vec<i64>>, layout: &str) -> TracedArray {
        let layout = if layout == "bars" { None } else { Some(layout) };
        TracedArray::new(self, id, values.into(), layout, None, Location::caller())
    }

    /// An array whose elements carry short names, drawn under the bars in place of the index.
    #[track_caller]
    pub fn labelled_array<S: AsRef<str>>(&self, id: &str, values: impl Into<Vec<i64>>, labels: &[S]) -> TracedArray {
        let labels: Vec<String> = labels.iter().map(|s| s.as_ref().to_string()).collect();
        TracedArray::new(self, id, values.into(), None, Some(labels), Location::caller())
    }

    /// A graph from the standard input shape.
    #[track_caller]
    pub fn graph(&self, id: &str, spec: &Json) -> TracedGraph {
        TracedGraph::new(self, id, spec, None, Location::caller())
    }

    /// A graph drawn in layers: "layers" (left to right), "layers-down", "layers-left", "layers-up".
    #[track_caller]
    pub fn graph_with_layout(&self, id: &str, spec: &Json, layout: &str) -> TracedGraph {
        TracedGraph::new(self, id, spec, Some(layout), Location::caller())
    }

    /// A graph with no nodes yet, to be grown with `add_node` and `add_edge`.
    #[track_caller]
    pub fn empty_graph(&self, id: &str, directed: bool) -> TracedGraph {
        TracedGraph::new(self, id, &empty_graph_spec(directed), None, Location::caller())
    }

    #[track_caller]
    pub fn empty_graph_with_layout(&self, id: &str, directed: bool, layout: &str) -> TracedGraph {
        TracedGraph::new(self, id, &empty_graph_spec(directed), Some(layout), Location::caller())
    }

    /// A grid from the standard input shape: a map (`cells`) or a table (`values`).
    #[track_caller]
    pub fn grid(&self, id: &str, spec: &Json) -> TracedGrid {
        TracedGrid::new(self, id, spec, Location::caller())
    }

    /// An empty table with one row and one column per label.
    #[track_caller]
    pub fn table<R: AsRef<str>, C: AsRef<str>>(&self, id: &str, row_labels: &[R], col_labels: &[C]) -> TracedGrid {
        let spec = Json::object(vec![
            ("row_labels", strings(row_labels)),
            ("col_labels", strings(col_labels)),
        ]);
        TracedGrid::new(self, id, &spec, Location::caller())
    }

    /// A hash table of `count` empty buckets, numbered from 0.
    #[track_caller]
    pub fn buckets(&self, id: &str, count: impl Int) -> TracedBuckets {
        TracedBuckets::new(self, id, crate::num::index(count), None, Location::caller())
    }

    /// Buckets headed by `labels` rather than 0, 1, 2, ...
    #[track_caller]
    pub fn labelled_buckets<S: AsRef<str>>(&self, id: &str, count: impl Int, labels: &[S]) -> TracedBuckets {
        TracedBuckets::new(
            self,
            id,
            crate::num::index(count),
            Some(strings(labels)),
            Location::caller(),
        )
    }

    /// A pool of linked nodes drawn as a "list" or as a "tree".
    #[track_caller]
    pub fn nodes(&self, id: &str, layout: &str) -> TracedNodes {
        TracedNodes::new(self, id, layout, Location::caller())
    }

    /// Points in two dimensions. `spec` gives x_min, x_max, y_min and y_max.
    #[track_caller]
    pub fn plane(&self, id: &str, spec: &Json) -> TracedPlane {
        TracedPlane::new(self, id, spec, Location::caller())
    }

    /// Pegs with `discs` discs of sizes 1 to `discs` stacked on the first, largest at the bottom.
    #[track_caller]
    pub fn pegs<S: AsRef<str>>(&self, id: &str, names: &[S], discs: impl Int) -> TracedPegs {
        TracedPegs::new(self, id, strings(names), discs.to_i64(), Location::caller())
    }

    /// A string of printable ASCII, drawn as a row of character tiles.
    #[track_caller]
    pub fn text(&self, id: &str, text: impl Into<String>) -> TracedText {
        TracedText::new(self, id, text.into(), Location::caller())
    }

    /// A line chart with the named series. The labels are a `&str` or `None`.
    #[track_caller]
    pub fn plot<'a, S: AsRef<str>>(
        &self,
        id: &str,
        series: &[S],
        x_label: impl Into<Option<&'a str>>,
        y_label: impl Into<Option<&'a str>>,
    ) -> TracedPlot {
        let series: Vec<String> = series.iter().map(|s| s.as_ref().to_string()).collect();
        TracedPlot::new(
            self,
            id,
            series,
            x_label.into(),
            y_label.into(),
            &PlotOptions::default(),
            Location::caller(),
        )
    }

    /// A line chart with options: a log scale, a fixed range or step series.
    #[track_caller]
    pub fn plot_with<'a, S: AsRef<str>>(
        &self,
        id: &str,
        series: &[S],
        x_label: impl Into<Option<&'a str>>,
        y_label: impl Into<Option<&'a str>>,
        options: &PlotOptions,
    ) -> TracedPlot {
        let series: Vec<String> = series.iter().map(|s| s.as_ref().to_string()).collect();
        TracedPlot::new(
            self,
            id,
            series,
            x_label.into(),
            y_label.into(),
            options,
            Location::caller(),
        )
    }

    /// A picture of a layered neural network. `layers` gives the number of neurons in each
    /// layer; empty `inputs` or `outputs` (`NO_LABELS`) leave the layer unnamed.
    #[track_caller]
    pub fn net<I: Int, S: AsRef<str>, T: AsRef<str>>(
        &self,
        id: &str,
        layers: &[I],
        inputs: &[S],
        outputs: &[T],
    ) -> TracedNet {
        let layers: Vec<i64> = layers.iter().map(|n| n.to_i64()).collect();
        let names = |list: Json| if list.is_empty() { Json::Null } else { list };
        TracedNet::new(
            self,
            id,
            layers,
            names(strings(inputs)),
            names(strings(outputs)),
            Location::caller(),
        )
    }

    /// A first-in, first-out queue of integers. The element type is inferred from the first push.
    #[track_caller]
    pub fn queue<T: Int>(&self, id: &str) -> TracedQueue<T> {
        TracedQueue::new(self, id, None, Location::caller())
    }

    /// A queue of the nodes of graph (or cells of grid) `of`: the panel shows their labels.
    #[track_caller]
    pub fn queue_of<T: Int>(&self, id: &str, of: &str) -> TracedQueue<T> {
        TracedQueue::new(self, id, Some(of), Location::caller())
    }

    #[track_caller]
    pub fn stack<T: Int>(&self, id: &str) -> TracedStack<T> {
        TracedStack::new(self, id, None, Location::caller())
    }

    #[track_caller]
    pub fn stack_of<T: Int>(&self, id: &str, of: &str) -> TracedStack<T> {
        TracedStack::new(self, id, Some(of), Location::caller())
    }

    /// A queue that always pops the value with the smallest priority; ties go to the smaller
    /// value, then to the earlier push.
    #[track_caller]
    pub fn priority_queue<T: Int>(&self, id: &str) -> TracedPriorityQueue<T> {
        TracedPriorityQueue::new(self, id, None, Location::caller())
    }

    #[track_caller]
    pub fn priority_queue_of<T: Int>(&self, id: &str, of: &str) -> TracedPriorityQueue<T> {
        TracedPriorityQueue::new(self, id, Some(of), Location::caller())
    }

    /// A list that only grows, for output such as a visiting order.
    #[track_caller]
    pub fn list<T: Int>(&self, id: &str) -> TracedList<T> {
        TracedList::new(self, id, None, Location::caller())
    }

    #[track_caller]
    pub fn list_of<T: Int>(&self, id: &str, of: &str) -> TracedList<T> {
        TracedList::new(self, id, Some(of), Location::caller())
    }

    /// A stack of short strings, such as operators or brackets.
    #[track_caller]
    pub fn symbol_stack(&self, id: &str) -> TracedSymbolStack {
        TracedSymbolStack::new(self, id, Location::caller())
    }

    /// A queue of short strings, such as process names.
    #[track_caller]
    pub fn symbol_queue(&self, id: &str) -> TracedSymbolQueue {
        TracedSymbolQueue::new(self, id, Location::caller())
    }

    /// A growing list of short strings.
    #[track_caller]
    pub fn symbol_list(&self, id: &str) -> TracedSymbolList {
        TracedSymbolList::new(self, id, Location::caller())
    }

    /// A priority queue of short strings. Ties go to the string that comes first by character code.
    #[track_caller]
    pub fn symbol_priority_queue(&self, id: &str) -> TracedSymbolPriorityQueue {
        TracedSymbolPriorityQueue::new(self, id, Location::caller())
    }

    // -- plumbing --------------------------------------------------------------------------

    /// Write the header line. The runner does this.
    pub fn header(&self, topic: &str, input: &str) {
        let header = Json::object(vec![
            ("trace", Json::Int(1)),
            ("topic", topic.into()),
            ("input", input.into()),
            ("lang", "rust".into()),
        ]);
        let mut line = header.dump();
        line.push('\n');
        self.inner.borrow_mut().write(line.as_bytes());
    }

    /// Write one event. Topics do not call this: the traced structures do.
    #[track_caller]
    pub fn emit(&self, op: &str, fields: Fields, at: Where) {
        let mut inner = self.inner.borrow_mut();
        if matches!(inner.sink, Sink::None) {
            return;
        }
        if let (Some(kind), Some((_, Json::Str(id)))) =
            (op.strip_suffix(".new"), fields.iter().find(|(k, _)| *k == "id"))
        {
            // The player draws one view per id: a second kind of structure under the same id
            // would replace the first on screen.
            let known = inner
                .kinds
                .entry(id.clone())
                .or_insert_with(|| kind.to_string())
                .clone();
            if known != kind {
                drop(inner);
                panic!("id {id:?} is already used by a {known}");
            }
        }
        if inner.paused {
            return;
        }
        let mut line = String::with_capacity(128);
        line.push_str("{\"op\":");
        write_string(&mut line, op);
        for (key, value) in &fields {
            line.push(',');
            write_string(&mut line, key);
            line.push(':');
            value.write(&mut line);
        }
        let _ = writeln!(line, ",\"line\":{}}}", at.line());
        inner.write(line.as_bytes());
    }
}

impl Inner {
    fn write(&mut self, bytes: &[u8]) {
        match &mut self.sink {
            Sink::None => {}
            Sink::Writer(out) => out.write_all(bytes).expect("cannot write the trace"),
            Sink::Memory(buffer) => buffer.extend_from_slice(bytes),
        }
    }
}

fn empty_graph_spec(directed: bool) -> Json {
    Json::object(vec![
        ("directed", Json::Bool(directed)),
        ("nodes", Json::Array(vec![])),
        ("edges", Json::Array(vec![])),
    ])
}

/// A JSON array of strings.
pub(crate) fn strings<S: AsRef<str>>(items: &[S]) -> Json {
    Json::Array(items.iter().map(|s| Json::Str(s.as_ref().to_string())).collect())
}

/// A string or null.
pub(crate) fn optional(text: Option<&str>) -> Json {
    text.map_or(Json::Null, Json::from)
}
