//! Abelian sandpile: drop grains one at a time; a cell holding four or more topples, one grain to each neighbour.
//!
//! A toppling can push neighbours to four in turn, so one grain may set off an avalanche. Grains
//! pushed over the edge of the grid are lost, which is why every avalanche ends. The pile it settles
//! into does not depend on the order in which unstable cells topple: that is what "abelian" means.

use algoviz::prelude::*;

type Heights = Vec<Vec<i64>>;

const SHADES: [&str; 4] = ["idle", "tree", "done", "frontier"]; // 0, 1, 2 and 3 grains; four or more is unstable
const STEPS: [(i64, i64); 4] = [(-1, 0), (0, 1), (1, 0), (0, -1)];

fn shade(height: i64) -> &'static str {
    if height < 4 { SHADES[height as usize] } else { "path" }
}

/// Write a cell's new height, coloured by how many grains it holds.
fn place(pile: &mut TracedGrid, r: i64, c: i64, height: i64) {
    pile.set(r, c, height);
    pile.mark(r, c, shade(height));
}

/// Drop one grain on (r, c) and topple until no cell holds four. Returns the topplings and the grains lost.
fn add_grain(pile: &mut TracedGrid, unstable: &mut TracedQueue<usize>, r: i64, c: i64) -> (i64, i64) {
    let mut height = pile.value(r, c) + 1;
    place(pile, r, c, height);
    if height == 4 {
        unstable.push(pile.cell(r, c));
    }
    let mut topplings = 0;
    let mut lost = 0;
    while !unstable.is_empty() {
        let cell = unstable.pop();
        let r = pile.row(cell) as i64;
        let c = pile.col(cell) as i64;
        height = pile.value(r, c) - 4;
        place(pile, r, c, height);
        topplings += 1;
        for (dr, dc) in STEPS {
            let nr = r + dr;
            let nc = c + dc;
            if nr < 0 || nr >= pile.rows() as i64 || nc < 0 || nc >= pile.cols() as i64 {
                lost += 1; // over the edge: this grain leaves the pile
                continue;
            }
            let grown = pile.value(nr, nc) + 1;
            place(pile, nr, nc, grown);
            if grown == 4 {
                unstable.push(pile.cell(nr, nc));
            }
        }
        if height >= 4 {
            unstable.push(cell); // it still holds four or more: it topples again later
        }
    }
    (topplings, lost)
}

fn heights(pile: &TracedGrid) -> Heights {
    let mut out = vec![vec![0; pile.cols()]; pile.rows()];
    for (r, row) in out.iter_mut().enumerate() {
        for (c, h) in row.iter_mut().enumerate() {
            *h = pile.value(r, c);
        }
    }
    out
}

/// Drop `grains` grains, at the centre or, given a Prng, on random cells. Returns the grains lost.
///
/// The first `detailed` grains are shown toppling by toppling. After that the pile is shown
/// every `show_every` grains: only the cells that changed are redrawn.
#[allow(clippy::too_many_arguments)]
fn sandpile(
    pile: &mut TracedGrid,
    unstable: &mut TracedQueue<usize>,
    chart: &TracedPlot,
    t: &Tracer,
    grains: i64,
    mut prng: Option<&mut Prng>,
    detailed: i64,
    show_every: i64,
) -> i64 {
    for r in 0..pile.rows() {
        for c in 0..pile.cols() {
            if pile.value(r, c) > 0 {
                pile.mark(r, c, shade(pile.value(r, c)));
            }
        }
    }
    let mut shown: Heights = Vec::new(); // what the picture shows while recording is paused
    let mut avalanches: Vec<(i64, i64)> = Vec::new(); // (grain, topplings), charted when the pile is next shown
    let mut lost = 0;
    for grain in 1..=grains {
        if grain == detailed + 1 {
            t.note(format!("Skipping ahead: from here on the pile is shown every {show_every} grains."));
            shown = heights(pile);
            t.pause();
        }
        let mut r = (pile.rows() / 2) as i64;
        let mut c = (pile.cols() / 2) as i64;
        if let Some(prng) = prng.as_deref_mut() {
            r = prng.next_int(pile.rows() as i64);
            c = prng.next_int(pile.cols() as i64);
        }
        let (topplings, fallen) = add_grain(pile, unstable, r, c);
        lost += fallen;
        if topplings > 0 {
            avalanches.push((grain, topplings));
        }
        if grain > detailed {
            if grain % show_every != 0 && grain != grains {
                continue;
            }
            t.resume();
            for rr in 0..pile.rows() {
                for cc in 0..pile.cols() {
                    if pile.value(rr, cc) != shown[rr][cc] {
                        let h = pile.value(rr, cc);
                        place(pile, rr as i64, cc as i64, h);
                    }
                }
            }
            shown = heights(pile);
        }
        for &(when, size) in &avalanches {
            chart.add("topplings", when, size);
        }
        avalanches.clear();
        t.set("grains dropped", grain);
        t.set("topplings", topplings);
        t.set("grains lost", lost);
        if grain > detailed {
            t.pause();
        }
    }
    t.resume();
    lost
}

pub fn run(input: &Json, t: &Tracer) {
    t.legend("tree", "1 grain");
    t.legend("done", "2 grains");
    t.legend("frontier", "3 grains");
    t.legend("path", "Unstable: 4 or more");
    let n = input["size"].as_i64();
    let mut prng: Option<Prng> = None;
    if input.contains("seed") {
        prng = Some(Prng::new(input["seed"].as_i64() as u64));
    }
    let mut start = Vec::new();
    let random_start = input.contains("start") && input["start"].as_str() == "random";
    for _ in 0..n {
        let mut row = Vec::new();
        for _ in 0..n {
            row.push(if random_start { prng.as_mut().unwrap().next_int(4i64) } else { 0 });
        }
        start.push(Json::from(row));
    }
    let mut pile = t.grid("pile", &Json::object(vec![("values", Json::Array(start))]));
    let mut unstable = t.queue_of("unstable", "pile");
    let chart = t.plot("avalanches", &["topplings"], "grain", "topplings");
    let random_drops = input["drop"].as_str() == "random";
    sandpile(
        &mut pile,
        &mut unstable,
        &chart,
        t,
        input["grains"].as_i64(),
        if random_drops { prng.as_mut() } else { None },
        input["detailed"].as_i64(),
        input["show_every"].as_i64(),
    );
}
