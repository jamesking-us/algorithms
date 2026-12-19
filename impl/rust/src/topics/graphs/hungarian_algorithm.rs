//! Hungarian algorithm: give each worker one job at the least total cost, by reducing a cost table until enough zeros line up.

use algoviz::prelude::*;

/// Take each row's smallest entry away from the whole row.
fn reduce_rows(table: &mut TracedGrid) {
    let n = table.rows();
    for r in 0..n {
        let mut smallest = table.get(r, 0);
        for c in 1..n {
            let value = table.get(r, c);
            smallest = smallest.min(value);
        }
        if smallest > 0 {
            for c in 0..n {
                table.set(r, c, table.value(r, c) - smallest);
            }
        }
    }
}

/// Take each column's smallest entry away from the whole column.
fn reduce_columns(table: &mut TracedGrid) {
    let n = table.rows();
    for c in 0..n {
        let mut smallest = table.get(0, c);
        for r in 1..n {
            let value = table.get(r, c);
            smallest = smallest.min(value);
        }
        if smallest > 0 {
            for r in 0..n {
                table.set(r, c, table.value(r, c) - smallest);
            }
        }
    }
}

/// Row r looks for a free column with a zero, moving earlier rows to other zeros if it must.
fn place(
    table: &TracedGrid,
    r: usize,
    tried: &mut [bool],
    col_of: &mut [Option<usize>],
    row_of: &mut [Option<usize>],
) -> bool {
    let n = table.rows();
    for c in 0..n {
        if table.value(r, c) == 0 && !tried[c] {
            tried[c] = true;
            let free = match row_of[c] {
                None => true,
                Some(other) => place(table, other, tried, col_of, row_of),
            };
            if free {
                col_of[r] = Some(c);
                row_of[c] = Some(r);
                return true;
            }
        }
    }
    false
}

/// As many zeros as possible with no two in the same row or column: a largest matching of rows to columns.
/// Returns the column matched to each row and the row matched to each column, None where there is none.
/// Each row in turn looks for a free column, moving earlier rows to other zeros if it must.
fn match_zeros(table: &TracedGrid) -> (Vec<Option<usize>>, Vec<Option<usize>>) {
    let n = table.rows();
    let mut col_of = vec![None; n];
    let mut row_of = vec![None; n];
    for r in 0..n {
        let mut tried = vec![false; n];
        place(table, r, &mut tried, &mut col_of, &mut row_of);
    }
    (col_of, row_of)
}

/// The fewest lines through rows and columns that cover every zero (König's construction).
/// Start from the rows without a matched zero. From a reached row, every zero leads to its
/// column; from a reached column, its matched zero leads back to a row. The lines are the
/// rows not reached and the columns reached: one line through each matched zero.
fn cover_zeros(table: &TracedGrid, col_of: &[Option<usize>], row_of: &[Option<usize>]) -> (Vec<bool>, Vec<bool>) {
    let n = table.rows();
    let mut reached_row = vec![false; n];
    let mut reached_col = vec![false; n];
    let mut work = Vec::new();
    for r in 0..n {
        reached_row[r] = col_of[r].is_none();
        if reached_row[r] {
            work.push(r);
        }
    }
    let mut next = 0;
    while next < work.len() {
        // the list grows while it is being read
        let r = work[next];
        for c in 0..n {
            if table.value(r, c) == 0 && !reached_col[c] {
                reached_col[c] = true;
                let back = row_of[c].unwrap(); // never None: a free column here would extend the matching
                reached_row[back] = true;
                work.push(back);
            }
        }
        next += 1;
    }
    let covered_row = reached_row.iter().map(|&reached| !reached).collect();
    (covered_row, reached_col)
}

/// Return the job given to each worker in a cheapest assignment, and its total cost.
/// `costs` holds what each worker (row) charges for each job (column). `table` starts as a
/// copy of it and is reduced in place: an assignment that is cheapest for one is cheapest for the other.
fn assign(costs: &TracedGrid, table: &mut TracedGrid, t: &Tracer) -> (Vec<usize>, i64) {
    let n = table.rows();
    reduce_rows(table);
    reduce_columns(table);

    let col_of;
    loop {
        let (cols, rows) = match_zeros(table);
        let mut matched = 0;
        for r in 0..n {
            if let Some(c) = cols[r] {
                table.mark(r, c, "frontier");
                matched += 1;
            }
        }
        t.set("independent zeros", matched);
        if matched == n {
            col_of = cols;
            break;
        }

        let (covered_row, covered_col) = cover_zeros(table, &cols, &rows);
        t.note(format!("{matched} lines cover every zero, fewer than {n}: the zeros cannot yet give everyone a job"));
        for r in 0..n {
            for c in 0..n {
                if (covered_row[r] || covered_col[c]) && cols[r] != Some(c) {
                    table.mark(r, c, "rejected");
                }
            }
        }

        let mut smallest = -1;
        let mut smallest_r = 0;
        let mut smallest_c = 0;
        for r in 0..n {
            for c in 0..n {
                if !covered_row[r] && !covered_col[c] {
                    let value = table.get(r, c);
                    if smallest == -1 || value < smallest {
                        smallest = value;
                        smallest_r = r;
                        smallest_c = c;
                    }
                }
            }
        }
        table.mark(smallest_r, smallest_c, "pivot");
        t.set("smallest uncovered", smallest);

        // Take it from every uncovered entry and give it to every entry under two lines.
        for r in 0..n {
            for c in 0..n {
                if !covered_row[r] && !covered_col[c] {
                    table.set(r, c, table.value(r, c) - smallest);
                } else if covered_row[r] && covered_col[c] {
                    table.set(r, c, table.value(r, c) + smallest);
                }
            }
        }
        for r in 0..n {
            for c in 0..n {
                if covered_row[r] || covered_col[c] || (r == smallest_r && c == smallest_c) {
                    table.mark(r, c, "idle");
                }
            }
        }
    }

    let col_of: Vec<usize> = col_of.into_iter().map(|c| c.unwrap()).collect();
    let mut total = 0;
    for r in 0..n {
        table.mark(r, col_of[r], "done");
        costs.mark(r, col_of[r], "done");
        total += costs.get(r, col_of[r]);
    }
    t.set("total cost", total);
    (col_of, total)
}

pub fn run(input: &Json, t: &Tracer) {
    let costs = t.grid("costs", &input["costs"]);
    let mut table = t.grid("reduced", &input["costs"]);
    assign(&costs, &mut table, t);
}
