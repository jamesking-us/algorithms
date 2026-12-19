//! Big integer arithmetic: add and multiply numbers of any length, one decimal digit at a time, carrying as on paper.

use algoviz::prelude::*;

// the rows of the addition table
const CARRY: usize = 0;
const ADDEND_X: usize = 1;
const ADDEND_Y: usize = 2;
const SUM: usize = 3;
// the rows of the multiplication table
const FACTOR_X: usize = 0;
const FACTOR_Y: usize = 1;
const PRODUCT: usize = 2;

/// A table with a column for each decimal place, the units on the right. The column headed k is worth 10^k.
/// numbers[r] fills row r, written from the right; the other rows start blank.
fn digit_table(rows: &[&str], numbers: &[&str], width: usize, t: &Tracer) -> TracedGrid {
    let mut values = Vec::new();
    for r in 0..rows.len() {
        let number = if r < numbers.len() { numbers[r].as_bytes() } else { &[] };
        let blank = width as i64 - number.len() as i64;
        let mut row = Vec::new();
        for c in 0..width as i64 {
            if c < blank {
                row.push(Json::Null);
            } else {
                let digit = (number[(c - blank) as usize] - b'0') as i64;
                row.push(Json::from(digit));
            }
        }
        values.push(Json::Array(row));
    }
    let mut places = Vec::new();
    for k in (0..width).rev() {
        places.push(k.to_string());
    }
    t.grid(
        "digits",
        &Json::object(vec![
            ("values", Json::Array(values)),
            ("row_labels", Json::from(rows)),
            ("col_labels", Json::from(places)),
        ]),
    )
}

/// The number in a row of the table, without leading zeros or blanks.
fn read_row(digits: &TracedGrid, row: usize) -> String {
    let mut text = String::new();
    for c in 0..digits.cols() {
        if !text.is_empty() || digits.value(row, c) != 0 {
            text.push((b'0' + digits.value(row, c) as u8) as char);
        }
    }
    if text.is_empty() { "0".to_string() } else { text }
}

/// Return x + y. Both are strings of decimal digits.
fn add(x: &str, y: &str, t: &Tracer) -> String {
    let m = x.len();
    let n = y.len();
    let width = m.max(n) + 1; // one more place for a final carry
    let mut digits = digit_table(&["carry", "x", "y", "x + y"], &["", x, y], width, t);
    let mut carry = 0;
    for k in 0..width - 1 {
        // place k, from the units up; its column is width - 1 - k
        let column = width - 1 - k;
        let mut total = carry;
        if k < m {
            total += digits.get(ADDEND_X, column);
        }
        if k < n {
            total += digits.get(ADDEND_Y, column);
        }
        digits.set(SUM, column, total % 10);
        carry = total / 10; // at most 9 + 9 + 1 = 19, so the carry is 0 or 1
        if carry > 0 {
            digits.set(CARRY, column - 1, carry); // written above the next place, as on paper
        }
    }
    if carry > 0 {
        digits.set(SUM, 0, carry);
    }
    read_row(&digits, SUM)
}

/// Return x × y by long multiplication: each digit of y times all of x, added into the product at its place.
fn multiply(x: &str, y: &str, t: &Tracer) -> String {
    let m = x.len();
    let n = y.len();
    let width = m + n; // a product of an m-digit and an n-digit number has at most m + n digits
    let mut digits = digit_table(&["x", "y", "x × y"], &[x, y], width, t);
    for j in 0..n {
        // digit j of y, from the units up
        digits.mark(FACTOR_Y, width - 1 - j, "active");
        let multiplier = digits.get(FACTOR_Y, width - 1 - j);
        let mut carry = 0;
        for i in 0..m {
            // digit i of x times digit j of y belongs at place i + j
            let column = width - 1 - (i + j);
            let digit = digits.get(FACTOR_X, width - 1 - i);
            let current = digits.get(PRODUCT, column);
            let total = current + digit * multiplier + carry; // at most 9 + 81 + 9 = 99
            digits.set(PRODUCT, column, total % 10);
            carry = total / 10;
            t.set("carry", carry);
        }
        digits.set(PRODUCT, width - 1 - (j + m), carry); // place j + m has not been written yet: no addition needed
        digits.mark(FACTOR_Y, width - 1 - j, "idle");
    }
    t.set("carry", Json::Null);
    read_row(&digits, PRODUCT)
}

pub fn run(input: &Json, t: &Tracer) {
    let x = input["x"].as_str();
    let y = input["y"].as_str();
    if input["operation"].as_str() == "add" {
        let result = add(x, y, t);
        t.note(format!("{x} + {y} = {result}"));
    } else {
        let result = multiply(x, y, t);
        t.note(format!("{x} × {y} = {result}"));
    }
}
