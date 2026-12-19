//! Wave function collapse: fill a grid with tiles so that every pair of neighbours is allowed by the rules.
//!
//! Every cell starts with every tile possible; the grid shows how many are left. Repeatedly collapse the
//! undecided cell with the fewest possibilities (ties broken at random) to one tile, chosen at random in
//! proportion to the tile weights, then propagate: a neighbour keeps only the tiles that some remaining tile of
//! the changed cell allows next to it, and every cell that loses a tile passes the change on. If a cell is left
//! with no tile at all, that is a contradiction: start again.

use std::collections::HashMap;

use algoviz::prelude::*;

const TILE_STATES: [&str; 6] = ["tree", "frontier", "done", "rejected", "pivot", "visited"];
const STEPS: [(i64, i64); 4] = [(-1, 0), (0, 1), (1, 0), (0, -1)];

type Options = Vec<Vec<i64>>; // one bit per tile still possible in each cell

/// The number of tiles in a set of options.
fn count(mut options: i64) -> i64 {
    let mut k = 0;
    while options != 0 {
        k += options & 1;
        options >>= 1;
    }
    k
}

/// The highest tile in a set of options: the only one, for a decided cell.
fn highest(mut options: i64) -> i64 {
    let mut tile = -1;
    while options != 0 {
        tile += 1;
        options >>= 1;
    }
    tile
}

/// One of the options, at random in proportion to its weight.
fn choose(options: i64, weights: &[i64], prng: &mut Prng) -> usize {
    let mut total = 0;
    for (tile, &w) in weights.iter().enumerate() {
        if (options >> tile & 1) != 0 {
            total += w;
        }
    }
    let mut x = prng.next_int(total);
    for (tile, &w) in weights.iter().enumerate() {
        if (options >> tile & 1) != 0 {
            if x < w {
                return tile;
            }
            x -= w;
        }
    }
    unreachable!("unreachable");
}

/// An undecided cell with the fewest options, at random among the ties; nothing when every cell is decided.
fn lowest(possible: &Options, prng: &mut Prng) -> Option<(usize, usize)> {
    let mut best = 0;
    let mut ties = Vec::new();
    for (r, row) in possible.iter().enumerate() {
        for (c, &options) in row.iter().enumerate() {
            let k = count(options);
            if k > 1 && (ties.is_empty() || k < best) {
                best = k;
                ties = vec![(r, c)];
            } else if k > 1 && k == best {
                ties.push((r, c));
            }
        }
    }
    if ties.is_empty() {
        return None;
    }
    Some(ties[prng.next_int(ties.len())])
}

/// Write the number of options; a decided cell takes its tile's colour, an empty one the contradiction's.
fn show(world: &mut TracedGrid, r: usize, c: usize, options: i64) {
    let k = count(options);
    world.set(r, c, k);
    if k == 1 {
        world.mark(r, c, TILE_STATES[highest(options) as usize]);
    } else if k == 0 {
        world.mark(r, c, "path");
    }
}

/// Spread the change at (r, c) to its neighbours, and theirs. False on a contradiction.
fn propagate(world: &mut TracedGrid, possible: &mut Options, allowed: &[i64], r: usize, c: usize) -> bool {
    let mut stack = vec![(r, c)];
    while let Some((r, c)) = stack.pop() {
        let mut support = 0; // every tile that some remaining tile of (r, c) allows next to it
        for (tile, &a) in allowed.iter().enumerate() {
            if (possible[r][c] >> tile & 1) != 0 {
                support |= a;
            }
        }
        for (dr, dc) in STEPS {
            let rr = r as i64 + dr;
            let cc = c as i64 + dc;
            if 0 <= rr && rr < world.rows() as i64 && 0 <= cc && cc < world.cols() as i64 {
                let (rr, cc) = (rr as usize, cc as usize);
                let narrowed = possible[rr][cc] & support;
                if narrowed != possible[rr][cc] {
                    possible[rr][cc] = narrowed;
                    show(world, rr, cc, narrowed);
                    if narrowed == 0 {
                        return false;
                    }
                    stack.push((rr, cc));
                }
            }
        }
    }
    true
}

/// Fill the grid; start over after a contradiction. Returns the tile of every cell.
fn wave_function_collapse(
    world: &mut TracedGrid,
    t: &Tracer,
    allowed: &[i64],
    weights: &[i64],
    prng: &mut Prng,
) -> Options {
    let tiles = weights.len() as i64;
    let full = (1 << tiles) - 1;
    let mut possible: Options = vec![vec![full; world.cols()]; world.rows()];
    let mut attempt = 1;
    t.set("attempt", attempt);
    loop {
        let Some((r, c)) = lowest(&possible, prng) else {
            let mut result = possible.clone();
            for row in result.iter_mut() {
                for options in row.iter_mut() {
                    *options = highest(*options);
                }
            }
            return result;
        };
        world.mark(r, c, "active");
        possible[r][c] = 1 << choose(possible[r][c], weights, prng);
        show(world, r, c, possible[r][c]);
        if !propagate(world, &mut possible, allowed, r, c) {
            t.note(
                "Contradiction: a cell has no tile left. Wave function collapse does not backtrack: clear the grid \
                 and start again.",
            );
            for rr in 0..world.rows() {
                for cc in 0..world.cols() {
                    if possible[rr][cc] != full {
                        world.set(rr, cc, tiles);
                        world.mark(rr, cc, "idle");
                        possible[rr][cc] = full;
                    }
                }
            }
            attempt += 1;
            t.set("attempt", attempt);
        }
    }
}

pub fn run(input: &Json, t: &Tracer) {
    let mut tiles: Vec<String> = Vec::new();
    let mut index: HashMap<String, usize> = HashMap::new();
    for name in input["tiles"].as_array() {
        index.insert(name.as_str().to_string(), tiles.len());
        tiles.push(name.as_str().to_string());
    }
    let n = tiles.len();
    let mut allowed = vec![0i64; n]; // allowed[a]: the tiles that may sit next to a
    for pair in input["neighbours"].as_array() {
        let a = index[pair[0].as_str()];
        let b = index[pair[1].as_str()];
        allowed[a] |= 1 << b;
        allowed[b] |= 1 << a;
    }
    t.legend("active", "Collapsing");
    for (k, tile) in tiles.iter().enumerate() {
        let mut name = tile.clone();
        if let Some(first) = name.get(0..1)
            && ("a"..="z").contains(&first)
        {
            name = first.to_uppercase() + &name[1..];
        }
        t.legend(TILE_STATES[k], &name);
    }
    t.legend("path", "Contradiction: no tile fits");
    let mut rules = Vec::new();
    let mut labels = Vec::new();
    for a in 0..n {
        let mut row = Vec::new();
        for b in 0..n {
            row.push(allowed[a] >> b & 1);
        }
        rules.push(Json::from(row));
        labels.push(Json::from(tiles[a].as_str()));
    }
    // 1: the two tiles may be neighbours
    t.grid(
        "rules",
        &Json::object(vec![
            ("values", Json::Array(rules)),
            ("row_labels", Json::Array(labels.clone())),
            ("col_labels", Json::Array(labels)),
        ]),
    );
    let rows = input["rows"].as_usize();
    let cols = input["cols"].as_usize();
    let mut values = Vec::new();
    for _ in 0..rows {
        values.push(Json::from(vec![n; cols]));
    }
    let mut world = t.grid("world", &Json::object(vec![("values", Json::Array(values))]));
    let weights = input["weights"].as_i64_vec();
    let mut prng = Prng::new(input["seed"].as_i64() as u64);
    wave_function_collapse(&mut world, t, &allowed, &weights, &mut prng);
}
