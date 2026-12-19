//! Points in two dimensions, line charts and pictures of neural networks.

use std::panic::Location;

use crate::num::index;
use crate::tracer::{Where, fields, optional};
use crate::{Int, Json, Num, PlotOptions, Tracer};

/// Points in two dimensions, optionally over a scalar field such as a fitness landscape.
pub struct TracedPlane {
    t: Tracer,
    id: String,
    x_min: f64,
    x_max: f64,
    y_min: f64,
    y_max: f64,
    x: Vec<f64>,
    y: Vec<f64>,
}

impl TracedPlane {
    pub(crate) fn new(t: &Tracer, id: &str, spec: &Json, at: Where) -> TracedPlane {
        let plane = TracedPlane {
            t: t.clone(),
            id: id.to_string(),
            x_min: spec["x_min"].as_f64(),
            x_max: spec["x_max"].as_f64(),
            y_min: spec["y_min"].as_f64(),
            y_max: spec["y_max"].as_f64(),
            x: Vec::new(),
            y: Vec::new(),
        };
        t.emit(
            "plane.new",
            fields![
                "id" => id,
                "x_min" => plane.x_min,
                "x_max" => plane.x_max,
                "y_min" => plane.y_min,
                "y_max" => plane.y_max,
                "x_label" => &spec["x_label"],
                "y_label" => &spec["y_label"],
            ],
            at,
        );
        plane
    }

    pub fn x_min(&self) -> f64 {
        self.x_min
    }
    pub fn x_max(&self) -> f64 {
        self.x_max
    }
    pub fn y_min(&self) -> f64 {
        self.y_min
    }
    pub fn y_max(&self) -> f64 {
        self.y_max
    }

    /// Sample f(x, y) on a cols-by-rows lattice that includes the edges, row by row from y_min,
    /// x varying fastest. Written as in every other language, so the samples agree to the bit.
    fn sample(&self, cols: usize, rows: usize, mut f: impl FnMut(f64, f64) -> f64) -> Vec<f64> {
        let mut values = Vec::with_capacity(cols * rows);
        for r in 0..rows {
            let y = self.y_min + (self.y_max - self.y_min) * r as f64 / (rows - 1) as f64;
            for c in 0..cols {
                let x = self.x_min + (self.x_max - self.x_min) * c as f64 / (cols - 1) as f64;
                values.push(f(x, y));
            }
        }
        values
    }

    /// Show the function f(x, y) over the plane, sampled on a cols-by-rows lattice. With
    /// `relief` it is drawn as a landscape; otherwise as colour fitted to its own range.
    #[track_caller]
    pub fn set_field(&self, cols: impl Int, rows: impl Int, f: impl FnMut(f64, f64) -> f64, relief: bool) {
        let at = Location::caller();
        let values = self.sample(index(cols), index(rows), f);
        self.t.emit(
            "plane.field",
            fields!["id" => &self.id, "cols" => cols.to_i64(), "rows" => rows.to_i64(), "values" => values, "relief" => relief],
            at,
        );
    }

    /// As `set_field`, with colours (and heights) on the fixed scale lo..hi, so they mean the
    /// same in every field drawn.
    #[track_caller]
    pub fn set_field_scaled(
        &self,
        cols: impl Int,
        rows: impl Int,
        f: impl FnMut(f64, f64) -> f64,
        relief: bool,
        lo: impl Num,
        hi: impl Num,
    ) {
        let at = Location::caller();
        let values = self.sample(index(cols), index(rows), f);
        self.t.emit(
            "plane.field",
            fields![
                "id" => &self.id,
                "cols" => cols.to_i64(),
                "rows" => rows.to_i64(),
                "values" => values,
                "relief" => relief,
                "lo" => lo.to_f64(),
                "hi" => hi.to_f64(),
            ],
            at,
        );
    }

    /// Add a point and return its number.
    #[track_caller]
    pub fn add(&mut self, x: impl Num, y: impl Num) -> usize {
        self.add_with(x, y, None, "dot")
    }

    /// Add a point with a label (or `None`) and a shape: "dot" or "diamond".
    #[track_caller]
    pub fn add_with<'a>(&mut self, x: impl Num, y: impl Num, label: impl Into<Option<&'a str>>, shape: &str) -> usize {
        let (x, y) = (x.to_f64(), y.to_f64());
        self.x.push(x);
        self.y.push(y);
        let point = self.x.len() - 1;
        self.t.emit(
            "plane.add",
            fields!["id" => &self.id, "point" => point, "x" => x, "y" => y, "label" => optional(label.into()), "shape" => shape],
            Location::caller(),
        );
        point
    }

    pub fn x(&self, point: impl Int) -> f64 {
        self.x[index(point)]
    }

    pub fn y(&self, point: impl Int) -> f64 {
        self.y[index(point)]
    }

    /// Move a point (`move` is a Rust keyword).
    #[track_caller]
    pub fn move_to(&mut self, point: impl Int, x: impl Num, y: impl Num) {
        let (x, y) = (x.to_f64(), y.to_f64());
        self.x[index(point)] = x;
        self.y[index(point)] = y;
        self.t.emit(
            "plane.move",
            fields!["id" => &self.id, "point" => point.to_i64(), "x" => x, "y" => y],
            Location::caller(),
        );
    }

    #[track_caller]
    pub fn remove(&self, point: impl Int) {
        self.t.emit(
            "plane.remove",
            fields!["id" => &self.id, "points" => [point.to_i64()]],
            Location::caller(),
        );
    }

    /// Remove several points in one step.
    #[track_caller]
    pub fn remove_all<I: Int>(&self, points: &[I]) {
        self.t.emit(
            "plane.remove",
            fields!["id" => &self.id, "points" => ints(points)],
            Location::caller(),
        );
    }

    #[track_caller]
    pub fn mark(&self, point: impl Int, state: &str) {
        self.t.emit(
            "plane.mark",
            fields!["id" => &self.id, "points" => [point.to_i64()], "state" => state],
            Location::caller(),
        );
    }

    /// Give several points the same state in one step.
    #[track_caller]
    pub fn mark_all<I: Int>(&self, points: &[I], state: &str) {
        self.t.emit(
            "plane.mark",
            fields!["id" => &self.id, "points" => ints(points), "state" => state],
            Location::caller(),
        );
    }

    /// Put the point in a numbered group, drawn as a colour.
    #[track_caller]
    pub fn group(&self, point: impl Int, group: impl Int) {
        self.t.emit(
            "plane.group",
            fields!["id" => &self.id, "point" => point.to_i64(), "group" => group.to_i64()],
            Location::caller(),
        );
    }

    /// Take the point out of any group.
    #[track_caller]
    pub fn ungroup(&self, point: impl Int) {
        self.t.emit(
            "plane.group",
            fields!["id" => &self.id, "point" => point.to_i64(), "group" => Json::Null],
            Location::caller(),
        );
    }

    /// Record that the function being optimised was evaluated at the point.
    #[track_caller]
    pub fn probe(&self, point: impl Int) {
        self.t.emit(
            "plane.probe",
            fields!["id" => &self.id, "point" => point.to_i64()],
            Location::caller(),
        );
    }

    /// Record that two points are being compared, measured or combined.
    #[track_caller]
    pub fn pair(&self, a: impl Int, b: impl Int) {
        self.t.emit(
            "plane.pair",
            fields!["id" => &self.id, "a" => a.to_i64(), "b" => b.to_i64()],
            Location::caller(),
        );
    }

    /// Draw a named line through the positions, replacing any earlier one of that name. `state`
    /// is a mark state or `None`. An empty list of points removes the line.
    #[track_caller]
    pub fn path<'a>(&self, name: &str, points: &[(f64, f64)], closed: bool, state: impl Into<Option<&'a str>>) {
        self.path_fill(name, points, closed, state, false);
    }

    /// As `path`; with `fill` the region the path encloses is shaded in its colour, and the path
    /// is closed.
    #[track_caller]
    pub fn path_fill<'a>(
        &self,
        name: &str,
        points: &[(f64, f64)],
        closed: bool,
        state: impl Into<Option<&'a str>>,
        fill: bool,
    ) {
        let positions: Vec<Json> = points.iter().map(|&(x, y)| Json::from([x, y])).collect();
        let mut fields = fields![
            "id" => &self.id,
            "name" => name,
            "points" => positions,
            "closed" => closed || fill,
            "state" => optional(state.into()),
        ];
        if fill {
            fields.push(("fill", Json::Bool(true)));
        }
        self.t.emit("plane.path", fields, Location::caller());
    }

    /// Add one more position to the end of a named line.
    #[track_caller]
    pub fn extend(&self, name: &str, x: impl Num, y: impl Num) {
        self.t.emit(
            "plane.extend",
            fields!["id" => &self.id, "name" => name, "x" => x.to_f64(), "y" => y.to_f64()],
            Location::caller(),
        );
    }
}

fn ints<I: Int>(items: &[I]) -> Vec<i64> {
    items.iter().map(|i| i.to_i64()).collect()
}

/// A line chart of numbers the algorithm produces as it runs.
pub struct TracedPlot {
    t: Tracer,
    id: String,
}

impl TracedPlot {
    pub(crate) fn new(
        t: &Tracer,
        id: &str,
        series: Vec<String>,
        x_label: Option<&str>,
        y_label: Option<&str>,
        options: &PlotOptions,
        at: Where,
    ) -> TracedPlot {
        let mut fields = fields!["id" => id, "series" => series.as_slice(), "x_label" => x_label, "y_label" => y_label];
        if options.log_y {
            fields.push(("y_scale", Json::from("log")));
        }
        if let Some((lo, hi)) = options.y_range {
            fields.push(("y_min", Json::from(lo)));
            fields.push(("y_max", Json::from(hi)));
        }
        if !options.steps.is_empty() {
            if let Some(unknown) = options
                .steps
                .iter()
                .find(|step| !series.iter().any(|name| name == *step))
            {
                panic!("no series named {unknown:?}");
            }
            let styles: Vec<&str> = series
                .iter()
                .map(|name| {
                    if options.steps.contains(&name.as_str()) {
                        "step"
                    } else {
                        "line"
                    }
                })
                .collect();
            fields.push(("styles", Json::from(styles)));
        }
        t.emit("plot.new", fields, at);
        TracedPlot {
            t: t.clone(),
            id: id.to_string(),
        }
    }

    /// Add a point to the end of a series.
    #[track_caller]
    pub fn add(&self, series: &str, x: impl Num, y: impl Num) {
        self.t.emit(
            "plot.add",
            fields!["id" => &self.id, "series" => series, "x" => x.to_f64(), "y" => y.to_f64()],
            Location::caller(),
        );
    }

    /// Draw a named horizontal line at height y, such as a threshold or a target, replacing any
    /// earlier one of that name.
    #[track_caller]
    pub fn reference(&self, name: &str, y: impl Num) {
        self.t.emit(
            "plot.reference",
            fields!["id" => &self.id, "name" => name, "y" => y.to_f64()],
            Location::caller(),
        );
    }

    /// Remove the named horizontal line.
    #[track_caller]
    pub fn clear_reference(&self, name: &str) {
        self.t.emit(
            "plot.reference",
            fields!["id" => &self.id, "name" => name, "y" => Json::Null],
            Location::caller(),
        );
    }
}

/// A picture of a layered, fully connected neural network. The network's numbers live in the
/// algorithm's own vectors; this shows them. Layer 0 is the inputs.
pub struct TracedNet {
    t: Tracer,
    id: String,
}

impl TracedNet {
    pub(crate) fn new(t: &Tracer, id: &str, layers: Vec<i64>, inputs: Json, outputs: Json, at: Where) -> TracedNet {
        t.emit(
            "net.new",
            fields!["id" => id, "layers" => layers, "inputs" => inputs, "outputs" => outputs],
            at,
        );
        TracedNet {
            t: t.clone(),
            id: id.to_string(),
        }
    }

    /// Show the weights and biases of the connections into `layer`. `weights[j][i]` is the
    /// weight from neuron i of the layer before to neuron j.
    #[track_caller]
    pub fn set_weights<R: AsRef<[f64]>>(&self, layer: impl Int, weights: &[R], biases: &[f64]) {
        let rows: Vec<Json> = weights.iter().map(|row| Json::from(row.as_ref())).collect();
        self.t.emit(
            "net.weights",
            fields!["id" => &self.id, "layer" => layer.to_i64(), "weights" => rows, "biases" => biases],
            Location::caller(),
        );
    }

    /// Show the outputs of the neurons in `layer`.
    #[track_caller]
    pub fn activate(&self, layer: impl Int, values: &[f64]) {
        self.t.emit(
            "net.activate",
            fields!["id" => &self.id, "layer" => layer.to_i64(), "values" => values],
            Location::caller(),
        );
    }

    /// Show the error signal at the neurons in `layer`.
    #[track_caller]
    pub fn error(&self, layer: impl Int, values: &[f64]) {
        self.t.emit(
            "net.error",
            fields!["id" => &self.id, "layer" => layer.to_i64(), "values" => values],
            Location::caller(),
        );
    }

    /// Stop showing outputs and error signals, ready for the next example.
    #[track_caller]
    pub fn clear(&self) {
        self.t.emit("net.clear", fields!["id" => &self.id], Location::caller());
    }
}
