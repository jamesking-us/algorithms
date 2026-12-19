//! The Rust tracer library of the algorithm visualizer.
//!
//! A [`Tracer`] writes trace events (spec/trace-v1.md) as JSON Lines. Algorithms never build
//! events by hand: they use the traced structures the tracer makes (`t.array`, `t.graph`,
//! `t.grid`, `t.queue`, ...), which behave like ordinary containers and record what is done to
//! them. Every recording call is `#[track_caller]`, so each event carries the line of the
//! topic's own source that made it. `Tracer::none()` records nothing.
//!
//! A topic is one file under `src/topics/`, with `pub fn run(input: &Json, t: &Tracer)`; see
//! docs/lang-rust.md.

mod array;
mod buckets;
pub mod fmath;
mod graph;
mod grid;
mod json;
mod nodes;
mod num;
mod plane;
mod prng;
mod seq;
mod text;
mod tracer;

pub use array::TracedArray;
pub use buckets::TracedBuckets;
pub use graph::{Edge, Neighbors, TracedGraph};
pub use grid::{GridNeighbors, TracedGrid};
pub use json::Json;
pub use nodes::{Node, TracedNodes};
pub use num::{Int, Num};
pub use plane::{TracedNet, TracedPlane, TracedPlot};
pub use prng::Prng;
pub use seq::{
    TracedList, TracedPriorityQueue, TracedQueue, TracedStack, TracedSymbolList, TracedSymbolPriorityQueue,
    TracedSymbolQueue, TracedSymbolStack,
};
pub use text::{TracedPegs, TracedText};
pub use tracer::{NO_LABELS, PlotOptions, Tracer};

/// The entry point of a topic: `pub fn run(input: &Json, t: &Tracer)`.
pub type TopicFn = fn(&Json, &Tracer);

/// Everything a topic needs: `use algoviz::prelude::*;`.
pub mod prelude {
    pub use crate::fmath;
    pub use crate::{
        Edge, Int, Json, NO_LABELS, Node, Num, PlotOptions, Prng, TracedArray, TracedBuckets, TracedGraph, TracedGrid,
        TracedList, TracedNet, TracedNodes, TracedPegs, TracedPlane, TracedPlot, TracedPriorityQueue, TracedQueue,
        TracedStack, TracedSymbolList, TracedSymbolPriorityQueue, TracedSymbolQueue, TracedSymbolStack, TracedText,
        Tracer,
    };
}
