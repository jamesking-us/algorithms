//! Egg dropping: the fewest drops that always find the highest floor an egg survives, with a few eggs to break.

use algoviz::prelude::*;

/// Words for the floors from low to high that are still to be tested.
fn span(low: i64, high: i64) -> String {
    if low > high {
        return "nothing is left to test".to_string();
    }
    if low == high {
        return format!("floor {low} is left to test");
    }
    format!("floors {low} to {high} are left to test")
}

/// Return the fewest drops that are always enough, however the eggs land, with this many eggs and floors.
fn egg_drop(eggs: i64, floors: i64, t: &Tracer) -> i64 {
    let mut row_labels = vec!["1 egg".to_string()];
    for e in 2..=eggs {
        row_labels.push(format!("{e} eggs"));
    }
    let mut col_labels = Vec::new();
    for f in 0..=floors {
        col_labels.push(f.to_string());
    }
    let mut drops = t.table("drops", &row_labels, &col_labels);
    // drops[e - 1][f]: the fewest drops that are always enough with e eggs and f floors to test
    let mut first = vec![vec![0i64; floors as usize + 1]; eggs as usize];
    // first[e - 1][f]: the floor that strategy drops from first
    for e in 1..=eggs {
        drops.set(e - 1, 0, 0); // no floors to test: no drops
    }
    for f in 1..=floors {
        drops.set(0, f, f); // one egg: try every floor from the bottom up
        first[0][f as usize] = 1;
    }

    for e in 2..=eggs {
        for f in 1..=floors {
            let mut best = -1;
            for x in 1..=f {
                // drop from floor x of the f
                let breaks = drops.get(e - 2, x - 1); // it breaks: the x - 1 floors below remain, with one egg fewer
                let survives = drops.get(e - 1, f - x); // it survives: the f - x floors above remain
                let worst = 1 + breaks.max(survives);
                if best == -1 || worst < best {
                    best = worst;
                    first[(e - 1) as usize][f as usize] = x;
                }
            }
            drops.set(e - 1, f, best);
        }
    }
    let fewest = drops.value(eggs - 1, floors);
    t.set("fewest drops", fewest);

    // Follow the strategy down its worst case: each drop goes the way that leaves more drops to make.
    let mut eggs_left = eggs;
    let mut floors_left = floors;
    let mut safe = 0; // floors safe + 1 to safe + floors_left are still in question
    while floors_left > 0 {
        let x = first[(eggs_left - 1) as usize][floors_left as usize];
        drops.mark(eggs_left - 1, floors_left, "path");
        let floor = safe + x;
        if eggs_left > 1 && drops.value(eggs_left - 2, x - 1) > drops.value(eggs_left - 1, floors_left - x) {
            t.note(format!(
                "Drop from floor {floor}. Worst case: it breaks, and {} with one egg fewer",
                span(safe + 1, floor - 1)
            ));
            eggs_left -= 1;
            floors_left = x - 1;
        } else {
            t.note(format!(
                "Drop from floor {floor}. Worst case: it survives, and {}",
                span(floor + 1, safe + floors_left)
            ));
            safe = floor;
            floors_left -= x;
        }
    }
    drops.mark(eggs_left - 1, floors_left, "path");
    fewest
}

pub fn run(input: &Json, t: &Tracer) {
    egg_drop(input["eggs"].as_i64(), input["floors"].as_i64(), t);
}
