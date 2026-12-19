//! Sparse matrix in compressed sparse row (CSR) form: only the nonzero entries are stored, row by
//! row, in two arrays, with a third saying where each row starts. Built from (row, column, value)
//! triples in any order with a counting pass, it gives a row's entries and a matrix-vector product
//! in time proportional to the entries, not to the size of the matrix.

use algoviz::prelude::*;

type Triple = [i64; 3]; // row, column, value

/// Row r's entries are values[row_start[r] .. row_start[r+1]-1], in the columns given by the same
/// slots of `columns`. row_start has one slot more than there are rows; its last slot is the count.
struct CsrMatrix {
    t: Tracer,
    rows: usize,
    matrix: TracedGrid, // the dense picture of the matrix, for showing which entry is touched
    row_start: TracedArray,
    columns: TracedArray,
    values: TracedArray,
}

impl CsrMatrix {
    fn new(t: &Tracer, rows: usize, triples: &[Triple], matrix: TracedGrid) -> CsrMatrix {
        let count = triples.len();
        let mut csr = CsrMatrix {
            t: t.clone(),
            rows,
            matrix,
            row_start: t.array("row start", vec![0; rows + 1]),
            columns: t.array("columns", vec![0; count]),
            values: t.array("values", vec![0; count]),
        };
        csr.build(triples);
        csr
    }

    /// A counting sort of the triples by row.
    fn build(&mut self, triples: &[Triple]) {
        // 1. Count the entries in each row, one slot to the right.
        self.t.note("Count the entries in each row");
        for &[r, _, _] in triples {
            let n = self.row_start.get(r + 1);
            self.row_start.set(r + 1, n + 1);
        }
        // 2. Running totals: now row_start[r] is where row r begins.
        self.t.note("Add up the counts: each row starts where the rows above it end");
        for r in 1..=self.rows {
            let before = self.row_start.get(r - 1);
            let here = self.row_start.get(r);
            self.row_start.set(r, before + here);
        }
        // 3. Drop each triple into the next free slot of its row, using row_start[r] as the cursor.
        self.t.note("Place each entry in the next free slot of its row");
        for &[r, c, v] in triples {
            self.matrix.mark(r, c, "active");
            let k = self.row_start.get(r);
            self.columns.set(k, c);
            self.values.set(k, v);
            self.row_start.set(r, k + 1);
            self.matrix.mark(r, c, "done");
        }
        // 4. Each cursor has moved to where the next row starts: shift them back by one row.
        self.t.note("Each cursor now points where the next row starts: shift them back by one");
        for r in (1..=self.rows).rev() {
            let start = self.row_start.get(r - 1);
            self.row_start.set(r, start);
        }
        self.row_start.set(0, 0);
    }

    /// The (column, value) entries of row r, read straight from its slots.
    fn row(&self, r: i64) -> Vec<(i64, i64)> {
        let start = self.row_start.get(r);
        let end = self.row_start.get(r + 1);
        self.columns.range("row", start, end - 1);
        self.values.range("row", start, end - 1);
        let mut entries = Vec::new();
        for k in start..end {
            let c = self.columns.get(k);
            let v = self.values.get(k);
            self.matrix.mark(r, c, "path");
            entries.push((c, v));
        }
        entries
    }

    /// y = A x: each row's sum runs over that row's stored entries only.
    fn multiply(&self, x: &TracedArray, y: &mut TracedArray) {
        for r in 0..self.rows {
            let start = self.row_start.get(r);
            let end = self.row_start.get(r + 1);
            self.columns.range("row", start, end - 1);
            self.values.range("row", start, end - 1);
            let mut total = 0;
            self.t.set("sum", total);
            for k in start..end {
                let c = self.columns.get(k);
                let v = self.values.get(k);
                let xc = x.get(c);
                self.matrix.mark(r, c, "active");
                total += v * xc;
                self.t.set("sum", total);
                self.matrix.mark(r, c, "done");
            }
            y.set(r, total);
        }
        self.columns.range("row", 0, -1);
        self.values.range("row", 0, -1);
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let rows = input["rows"].as_usize();
    let cols = input["cols"].as_usize();
    let triples: Vec<Triple> = input["triples"]
        .as_array()
        .iter()
        .map(|triple| [triple[0].as_i64(), triple[1].as_i64(), triple[2].as_i64()])
        .collect();
    let mut dense = vec![vec![Json::Null; cols]; rows];
    for &[r, c, v] in &triples {
        dense[r as usize][c as usize] = Json::Int(v);
    }
    let values: Vec<Json> = dense.into_iter().map(Json::Array).collect();
    let row_labels: Vec<String> = (0..rows).map(|r| r.to_string()).collect();
    let col_labels: Vec<String> = (0..cols).map(|c| c.to_string()).collect();
    let matrix = t.grid(
        "matrix",
        &Json::object(vec![
            ("values", Json::Array(values)),
            ("row_labels", row_labels.into()),
            ("col_labels", col_labels.into()),
        ]),
    );
    t.set("entries", triples.len());
    let csr = CsrMatrix::new(t, rows, &triples, matrix);
    let mut vectors: Option<(TracedArray, TracedArray)> = None;
    for operation in input["operations"].as_array() {
        if operation[0].as_str() == "row" {
            let r = operation[1].as_i64();
            let entries = csr.row(r);
            if !entries.is_empty() {
                let parts: Vec<String> = entries.iter().map(|(c, v)| format!("{v} in column {c}")).collect();
                t.note(format!("Row {r}: {}", parts.join(", ")));
            } else {
                t.note(format!("Row {r} is empty: it starts where it ends"));
            }
        } else {
            let (x, y) = vectors
                .get_or_insert_with(|| (t.array("x", input["vector"].as_i64_vec()), t.array("y", vec![0; rows])));
            csr.multiply(x, y);
        }
    }
}
