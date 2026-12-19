//! Langton's ant: on a white cell turn right, on a black cell turn left; flip the cell and step forward.
//!
//! Two rules and a board of white cells give a hundred steps of tidy patterns, ten thousand steps
//! of apparent chaos, and then a "highway" that the ant builds for ever, repeating every 104 steps.

use algoviz::prelude::*;

const HEADINGS: [&str; 4] = ["up", "right", "down", "left"];
const DR: [i64; 4] = [-1, 0, 1, 0]; // a step in each heading, in the same order
const DC: [i64; 4] = [0, 1, 0, -1];

fn colour(black: bool) -> &'static str {
    if black { "done" } else { "idle" }
}

/// After steps that were not shown, redraw the cells that changed and the ant. Returns where the ant is drawn.
#[allow(clippy::too_many_arguments)]
fn catch_up(
    board: &TracedGrid,
    t: &Tracer,
    black: &[bool],
    shown: &mut [bool],
    shown_ant: Option<usize>,
    ant: Option<usize>,
    heading: usize,
    step: i64,
) -> Option<usize> {
    for cell in 0..board.size() {
        if Some(cell) != ant && (black[cell] != shown[cell] || Some(cell) == shown_ant) {
            board.mark_cell(cell, colour(black[cell]));
            shown[cell] = black[cell];
        }
    }
    if let Some(ant) = ant {
        board.mark_cell(ant, "active");
        t.set("heading", HEADINGS[heading]);
    }
    t.set("step", step);
    ant
}

/// Move the ant `steps` times, or until it walks off the board. Returns the number of steps taken.
/// The first `detailed_steps` steps are shown one by one; after that the board is shown every
/// `show_every` steps.
#[allow(clippy::too_many_arguments)]
fn langtons_ant(
    board: &TracedGrid,
    t: &Tracer,
    black: &mut [bool],
    r: i64,
    c: i64,
    heading: usize,
    steps: i64,
    detailed_steps: i64,
    show_every: i64,
) -> i64 {
    let rows = board.rows() as i64;
    let cols = board.cols() as i64;
    let (mut r, mut c, mut heading) = (r, c, heading);
    board.mark(r, c, "active");
    t.set("heading", HEADINGS[heading]);
    let mut shown = black.to_vec(); // what is on screen, which lags behind while recording is paused
    let mut shown_ant: Option<usize> = None;
    let mut paused = false;
    let mut step = 0;
    while step < steps {
        if step == detailed_steps {
            t.note(format!("Skipping ahead: from here on the board is shown every {show_every} steps."));
            t.pause();
            paused = true;
            shown = black.to_vec();
            shown_ant = Some(board.cell(r, c));
        }
        let cell = board.cell(r, c);
        if black[cell] {
            heading = (heading + 3) % 4; // on black, turn left
        } else {
            heading = (heading + 1) % 4; // on white, turn right
        }
        black[cell] = !black[cell]; // flip the cell
        board.mark(r, c, colour(black[cell]));
        r += DR[heading]; // and step forward
        c += DC[heading];
        step += 1;
        if r < 0 || r >= rows || c < 0 || c >= cols {
            break;
        }
        board.mark(r, c, "active");
        t.set("heading", HEADINGS[heading]);
        t.set("step", step);
        if paused && step % show_every == 0 && step < steps {
            t.resume();
            shown_ant = catch_up(board, t, black, &mut shown, shown_ant, Some(board.cell(r, c)), heading, step);
            t.pause();
        }
    }
    let on_board = r >= 0 && r < rows && c >= 0 && c < cols;
    if paused {
        t.resume();
        catch_up(
            board,
            t,
            black,
            &mut shown,
            shown_ant,
            if on_board { Some(board.cell(r, c)) } else { None },
            heading,
            step,
        );
    } else if !on_board {
        t.set("step", step);
    }
    if !on_board {
        t.note(format!("The ant has walked off the board after {step} steps."));
    }
    step
}

fn heading_index(name: &str) -> usize {
    for (k, heading) in HEADINGS.iter().enumerate() {
        if *heading == name {
            return k;
        }
    }
    0
}

pub fn run(input: &Json, t: &Tracer) {
    let board = t.grid("board", &input["board"]);
    let mut black: Vec<bool> = Vec::new();
    for line in input["board"]["cells"].as_array() {
        for ch in line.as_str().chars() {
            black.push(ch == 'B');
        }
    }
    for (cell, &is_black) in black.iter().enumerate().take(board.size()) {
        if is_black {
            board.mark_cell(cell, "done");
        }
    }
    let r = input["ant"][0].as_i64();
    let c = input["ant"][1].as_i64();
    langtons_ant(
        &board,
        t,
        &mut black,
        r,
        c,
        heading_index(input["heading"].as_str()),
        input["steps"].as_i64(),
        input["detailed_steps"].as_i64(),
        input["show_every"].as_i64(),
    );
}
