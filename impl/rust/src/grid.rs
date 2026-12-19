//! A rectangle of cells, used as a map with walls or as a table of numbers.

use std::panic::Location;

use crate::num::index;
use crate::tracer::{Where, fields};
use crate::{Int, Json, Num, Tracer};

pub struct TracedGrid {
    t: Tracer,
    id: String,
    rows: usize,
    cols: usize,
    labelled_rows: bool,
    wall: Vec<bool>,
    v: Vec<i64>,
    real: Vec<f64>,
}

impl TracedGrid {
    pub(crate) fn new(t: &Tracer, id: &str, spec: &Json, at: Where) -> TracedGrid {
        let cells = &spec["cells"];
        let values = &spec["values"];
        let (rows, cols) = if !cells.is_null() {
            (cells.len(), cells[0].as_str().len())
        } else if !values.is_null() {
            (values.len(), values[0].len())
        } else {
            (spec["row_labels"].len(), spec["col_labels"].len())
        };
        let mut g = TracedGrid {
            t: t.clone(),
            id: id.to_string(),
            rows,
            cols,
            labelled_rows: !spec["row_labels"].is_null(),
            wall: vec![false; rows * cols],
            v: vec![0; rows * cols],
            real: vec![0.0; rows * cols],
        };
        let mut walls = Vec::new();
        for r in 0..rows {
            for c in 0..cols {
                if !cells.is_null() && cells[r].as_str().as_bytes()[c] == b'#' {
                    g.wall[r * cols + c] = true;
                    walls.push(Json::from([r, c]));
                }
                if !values.is_null() && !values[r][c].is_null() {
                    g.v[r * cols + c] = values[r][c].as_i64();
                    g.real[r * cols + c] = values[r][c].as_f64();
                }
            }
        }
        t.emit(
            "grid.new",
            fields![
                "id" => id,
                "rows" => rows,
                "cols" => cols,
                "walls" => Json::Array(walls),
                "values" => values,
                "row_labels" => &spec["row_labels"],
                "col_labels" => &spec["col_labels"],
            ],
            at,
        );
        g
    }

    pub fn rows(&self) -> usize {
        self.rows
    }

    pub fn cols(&self) -> usize {
        self.cols
    }

    /// The number of cells.
    pub fn size(&self) -> usize {
        self.rows * self.cols
    }

    /// The single number that names cell (r, c), and back again.
    pub fn cell(&self, r: impl Int, c: impl Int) -> usize {
        index(r) * self.cols + index(c)
    }

    pub fn row(&self, cell: impl Int) -> usize {
        index(cell) / self.cols
    }

    pub fn col(&self, cell: impl Int) -> usize {
        index(cell) % self.cols
    }

    pub fn is_wall(&self, r: impl Int, c: impl Int) -> bool {
        self.wall[self.cell(r, c)]
    }

    /// The open cells above, right of, below and left of `cell`, in that order, as cell numbers.
    /// Each is recorded as an inspection when the iterator produces it.
    #[track_caller]
    pub fn neighbors(&self, cell: impl Int) -> GridNeighbors {
        let (r, c) = (self.row(cell) as i64, self.col(cell) as i64);
        let mut open = Vec::new();
        for (dr, dc) in [(-1, 0), (0, 1), (1, 0), (0, -1)] {
            let (nr, nc) = (r + dr, c + dc);
            if nr >= 0 && nr < self.rows as i64 && nc >= 0 && nc < self.cols as i64 && !self.is_wall(nr, nc) {
                open.push(self.cell(nr, nc));
            }
        }
        GridNeighbors {
            t: self.t.clone(),
            id: self.id.clone(),
            cols: self.cols,
            cells: open,
            k: 0,
            at: Location::caller(),
        }
    }

    /// The cell's value, recorded as a read (0 if never set).
    #[track_caller]
    pub fn get(&self, r: impl Int, c: impl Int) -> i64 {
        self.t.emit(
            "grid.get",
            fields!["id" => &self.id, "r" => r.to_i64(), "c" => c.to_i64()],
            Location::caller(),
        );
        self.v[self.cell(r, c)]
    }

    /// The cell's value, untraced.
    pub fn value(&self, r: impl Int, c: impl Int) -> i64 {
        self.v[self.cell(r, c)]
    }

    #[track_caller]
    pub fn set(&mut self, r: impl Int, c: impl Int, value: impl Int) {
        let k = self.cell(r, c);
        self.v[k] = value.to_i64();
        self.real[k] = value.to_i64() as f64;
        self.t.emit(
            "grid.set",
            fields!["id" => &self.id, "r" => r.to_i64(), "c" => c.to_i64(), "value" => value.to_i64()],
            Location::caller(),
        );
    }

    /// Show the cell empty again. Its value reads as 0.
    #[track_caller]
    pub fn clear(&mut self, r: impl Int, c: impl Int) {
        let k = self.cell(r, c);
        self.v[k] = 0;
        self.real[k] = 0.0;
        self.t.emit(
            "grid.set",
            fields!["id" => &self.id, "r" => r.to_i64(), "c" => c.to_i64(), "value" => Json::Null],
            Location::caller(),
        );
    }

    /// Read a cell that holds a real number.
    #[track_caller]
    pub fn get_real(&self, r: impl Int, c: impl Int) -> f64 {
        self.t.emit(
            "grid.get",
            fields!["id" => &self.id, "r" => r.to_i64(), "c" => c.to_i64()],
            Location::caller(),
        );
        self.real[self.cell(r, c)]
    }

    /// The cell's real value, untraced.
    pub fn real_value(&self, r: impl Int, c: impl Int) -> f64 {
        self.real[self.cell(r, c)]
    }

    /// Write a real number into a cell. Its integer value is the real truncated toward zero.
    #[track_caller]
    pub fn set_real(&mut self, r: impl Int, c: impl Int, value: impl Num) {
        let k = self.cell(r, c);
        let value = value.to_f64();
        self.real[k] = value;
        self.v[k] = value as i64;
        self.t.emit(
            "grid.set",
            fields!["id" => &self.id, "r" => r.to_i64(), "c" => c.to_i64(), "value" => value],
            Location::caller(),
        );
    }

    /// Show a short text in a cell, such as "∞", "T" or an arrow. Its value reads as 0.
    #[track_caller]
    pub fn set_text(&mut self, r: impl Int, c: impl Int, text: &str) {
        let k = self.cell(r, c);
        self.v[k] = 0;
        self.real[k] = 0.0;
        self.t.emit(
            "grid.text",
            fields!["id" => &self.id, "r" => r.to_i64(), "c" => c.to_i64(), "text" => text],
            Location::caller(),
        );
    }

    #[track_caller]
    pub fn mark(&self, r: impl Int, c: impl Int, state: &str) {
        self.t.emit(
            "grid.mark",
            fields!["id" => &self.id, "r" => r.to_i64(), "c" => c.to_i64(), "state" => state],
            Location::caller(),
        );
    }

    #[track_caller]
    pub fn set_cell(&mut self, cell: impl Int, value: impl Int) {
        let (r, c) = (self.row(cell), self.col(cell));
        self.set(r, c, value);
    }

    #[track_caller]
    pub fn mark_cell(&self, cell: impl Int, state: &str) {
        self.mark(self.row(cell), self.col(cell), state);
    }

    /// Add an empty row at the bottom of a table without row labels; return its index.
    #[track_caller]
    pub fn add_row(&mut self) -> usize {
        self.grow(Json::Null, false, Location::caller())
    }

    /// Add an empty row with this label at the bottom of a table made with row labels.
    #[track_caller]
    pub fn add_labelled_row(&mut self, label: &str) -> usize {
        self.grow(Json::from(label), true, Location::caller())
    }

    #[track_caller]
    fn grow(&mut self, label: Json, labelled: bool, at: Where) -> usize {
        if labelled != self.labelled_rows {
            panic!("a new row needs a label exactly when the table has row labels");
        }
        let cells = self.wall.len() + self.cols;
        self.wall.resize(cells, false);
        self.v.resize(cells, 0);
        self.real.resize(cells, 0.0);
        self.rows += 1;
        self.t
            .emit("grid.add_row", fields!["id" => &self.id, "label" => label], at);
        self.rows - 1
    }
}

/// The open neighbours of a cell; see `TracedGrid::neighbors`.
pub struct GridNeighbors {
    t: Tracer,
    id: String,
    cols: usize,
    cells: Vec<usize>,
    k: usize,
    at: Where,
}

impl Iterator for GridNeighbors {
    type Item = usize;

    fn next(&mut self) -> Option<usize> {
        let cell = *self.cells.get(self.k)?;
        self.k += 1;
        self.t.emit(
            "grid.inspect",
            fields!["id" => &self.id, "r" => cell / self.cols, "c" => cell % self.cols],
            self.at,
        );
        Some(cell)
    }
}
