//! N-Queens: place n queens on an n-by-n board so that no two attack each other, by backtracking.

use algoviz::prelude::*;

/// Does a queen in an earlier row share this square's column or one of its diagonals?
fn attacked(queens: &[i64], row: i64, col: i64) -> bool {
    for (r, &queen) in queens.iter().enumerate() {
        if queen == col || (queen - col).abs() == row - r as i64 {
            return true;
        }
    }
    false
}

/// Put a queen in this row and in every row below it. Return false if that cannot be done.
fn place(board: &mut TracedGrid, t: &Tracer, queens: &mut Vec<i64>, row: i64) -> bool {
    t.enter("place", &[("row", row.into())]);
    let n = board.rows() as i64;
    if row == n {
        t.exit();
        return true; // every row has its queen
    }
    for col in 0..n {
        if attacked(queens, row, col) {
            board.mark(row, col, "rejected");
            continue;
        }
        queens.push(col);
        board.set(row, col, 1);
        board.mark(row, col, "active");
        if place(board, t, queens, row + 1) {
            t.exit();
            return true;
        }
        queens.pop(); // backtrack: the rows below cannot be completed with a queen here
        board.set(row, col, 0);
        board.mark(row, col, "rejected");
    }
    for col in 0..n {
        board.mark(row, col, "idle"); // the row is exhausted: wipe it before going back up
    }
    t.exit();
    false
}

/// Return the column of the queen in each row for the first solution found, or an empty list if there is none.
fn n_queens(n: usize, t: &Tracer) -> Vec<i64> {
    let mut rows = Vec::new();
    let mut cols = Vec::new();
    for k in 0..n {
        rows.push((k + 1).to_string());
        cols.push(((b'a' + k as u8) as char).to_string());
    }
    let mut board = t.table("board", &rows, &cols);
    let mut queens = Vec::new(); // queens[r] is the column of the queen in row r
    if place(&mut board, t, &mut queens, 0) {
        for row in 0..n {
            board.mark(row, queens[row], "done");
        }
    } else {
        t.note("Every square of the first row has been tried: the queens do not fit");
    }
    queens
}

pub fn run(input: &Json, t: &Tracer) {
    n_queens(input["n"].as_usize(), t);
}
