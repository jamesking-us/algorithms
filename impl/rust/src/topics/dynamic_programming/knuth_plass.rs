//! Knuth-Plass line breaking: split a paragraph into lines of a given width so that the lines are as even as
//! possible, instead of filling each line as full as it will go.
//!
//! A line of words i..j-1 is as long as their letters plus one space between each pair. Its badness is the
//! square of the room left over, except on the last line, which may end short for free. First fit puts each
//! word on the current line if it fits and starts a new line if not. Least badness tries every place to
//! break: best[j], the least total badness of a paragraph that ends a line after word j, is the smallest
//! best[i] + badness(i, j) over every line i..j-1 that fits.

use algoviz::prelude::*;

/// Alternate lines of a layout in these colours.
const LINE_STATES: [&str; 2] = ["frontier", "tree"];

/// The width of a line holding words i..j-1, with one space between neighbours.
fn line_width(lengths: &[i64], i: usize, j: usize) -> i64 {
    let mut width = j as i64 - i as i64 - 1;
    for &length in &lengths[i..j] {
        width += length;
    }
    width
}

/// The square of the space left on a line; the last line may end short for free.
fn badness(width: i64, room: i64, last: bool) -> i64 {
    if last { 0 } else { (room - width) * (room - width) }
}

/// Fill each line as far as it will go. Returns the index after the last word of every line.
fn first_fit(words: &TracedArray, room: i64) -> Vec<usize> {
    let mut breaks = Vec::new();
    let mut start = 0;
    let mut width = 0;
    for k in 0..words.size() {
        let length = words.get(k);
        if k > start && width + 1 + length > room {
            breaks.push(k); // word k does not fit: the line ends before it
            start = k;
            width = length;
        } else {
            width = if k == start { length } else { width + 1 + length };
        }
        words.range("line", start, k);
    }
    breaks.push(words.size());
    words.range("line", 1, 0);
    breaks
}

/// Fill best[j] for every j by trying each line that can end after word j. Returns the chosen line ends.
fn least_badness(
    words: &TracedArray,
    best: &mut TracedGrid,
    names: &[String],
    lengths: &[i64],
    room: i64,
) -> Vec<usize> {
    let n = lengths.len();
    let mut starts = vec![0usize; n + 1]; // where the last line of the best paragraph up to j begins
    best.set(0, 0, 0);
    for j in 1..=n {
        words.pointer("line ends", j - 1);
        let mut choice: Option<usize> = None;
        let mut lowest = 0;
        for i in (0..j).rev() {
            // longer and longer last lines, until one no longer fits
            let width = line_width(lengths, i, j);
            if width > room {
                break;
            }
            words.range("line", i, j - 1);
            let cost = best.get(0, i) + badness(width, room, j == n);
            if choice.is_none() || cost < lowest {
                choice = Some(i);
                lowest = cost;
            }
        }
        best.set(0, j, lowest);
        let choice = choice.expect("a word is wider than the line");
        starts[j] = choice;
        best.set_text(1, j, &names[choice]);
    }
    words.range("line", 1, 0);
    words.pointer("line ends", -1);
    let mut breaks = Vec::new();
    let mut j = n;
    while j > 0 {
        // follow the choices back from the end
        best.mark(0, j, "path");
        breaks.push(j);
        j = starts[j];
    }
    best.mark(0, 0, "path");
    breaks.reverse();
    breaks
}

fn total_badness(lengths: &[i64], breaks: &[usize], room: i64) -> i64 {
    let mut total = 0;
    let mut start = 0;
    for &end in breaks {
        total += badness(line_width(lengths, start, end), room, end == lengths.len());
        start = end;
    }
    total
}

/// Set the paragraph on the page: a box for each word, and the room left over on each line shaded.
fn draw(page: &mut TracedPlane, names: &[String], lengths: &[i64], breaks: &[usize], room: i64) {
    let mut start = 0;
    for (line, &end) in breaks.iter().enumerate() {
        let y = 0.0 - line as f64;
        let mut x = 0.0;
        for k in start..end {
            let length = lengths[k] as f64;
            page.path_fill(
                &format!("word {}", k + 1),
                &[(x, y - 0.3), (x + length, y - 0.3), (x + length, y + 0.3), (x, y + 0.3)],
                true,
                LINE_STATES[line % 2],
                true,
            );
            page.add_with(x + length / 2.0, y, names[k].as_str(), "dot");
            x += length + 1.0;
        }
        x -= 1.0;
        if end < lengths.len() && x < room as f64 {
            let margin = room as f64;
            page.path_fill(
                &format!("room {}", line + 1),
                &[(x, y - 0.3), (margin, y - 0.3), (margin, y + 0.3), (x, y + 0.3)],
                true,
                "rejected",
                true,
            );
        }
        start = end;
    }
}

fn page(t: &Tracer, id: &str, room: i64, lines: usize) -> TracedPlane {
    let lines = lines as i64;
    let plane = t.plane(
        id,
        &Json::object(vec![
            ("x_min", Json::from(-1)),
            ("x_max", Json::from(room + 1)),
            ("y_min", Json::from(-lines)),
            ("y_max", Json::from(1)),
        ]),
    );
    let margin = room as f64;
    plane.path(
        "margin",
        &[(margin, 0.6), (margin, 0.4 - lines as f64)],
        false,
        "target",
    );
    plane
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("rejected", "Room left over");
    t.legend("target", "Right margin");
    let names: Vec<String> = input["text"].as_str().split(' ').map(str::to_string).collect();
    let room = input["width"].as_i64();
    let lengths: Vec<i64> = names.iter().map(|name| name.len() as i64).collect();
    let words = t.labelled_array("words", lengths.clone(), &names);
    t.set("width", room);

    t.note("First fit: put each word on the current line if it fits there");
    let greedy = first_fit(&words, room);
    t.set("first fit badness", total_badness(&lengths, &greedy, room));
    let mut greedy_page = page(t, "first fit", room, greedy.len());
    draw(&mut greedy_page, &names, &lengths, &greedy, room);

    t.note("Least badness: best[j] is the least total badness of the paragraph up to a line ending after word j");
    let mut columns = vec!["start".to_string()];
    columns.extend(names.iter().cloned());
    let mut best = t.table("best", &["badness", "line starts"], &columns);
    let chosen = least_badness(&words, &mut best, &names, &lengths, room);
    t.set("least badness", total_badness(&lengths, &chosen, room));
    let mut chosen_page = page(t, "least badness", room, chosen.len());
    draw(&mut chosen_page, &names, &lengths, &chosen, room);
}
